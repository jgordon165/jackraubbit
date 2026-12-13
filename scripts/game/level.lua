-- A level being played: the map (kept by the engine), its events (enemies,
-- pick-ups, springs, platforms ...), bullets, palette effects and the
-- panel. Everything moves in the original's 64 steps a second and its
-- fixed point (game/fixed.lua); `ms` is the level's clock in milliseconds.
local fx = require("game.fixed")
local anim = require("game.anim")
local Player = require("game.player")

local F1, F2, F4, F8, F10, F16, F32 = fx.F1, fx.F2, fx.F4, fx.F8, fx.F10, fx.F16, fx.F32
local I, F, T, FT = fx.I, fx.F, fx.T, fx.FT
local LW, LH = fx.LW, fx.LH

local L = {}
L.__index = L

L.VIEW_H = 200 - 33          -- the view above the panel
L.T_START = 500              -- the white-in at the start
L.T_END = 1000
L.T_FLASH = 100              -- an enemy hit flashes this long
L.T_BULLET = 1000
L.ES_SLOW, L.ES_FAST = F(80), F(240)

-- Event animation slots.
local E_LEFT, E_RIGHT, E_LFINISH, E_RFINISH, E_LSHOOT, E_RSHOOT, E_NOANIM = 0, 1, 2, 3, 4, 5, 6
-- Level sounds (lvl.level_sounds): 1 jump, 2 hurt, 6 end count, 7 done, 9 lose bird.
-- Misc animations: 0 sparkle, 1 devan's head, 2 explosion 1, 3 explosion 2.

local function s8(v) if v >= 128 then return v - 256 end return v end

local function key(x, y) return y * LW + x end

-- Loads LEVELn.xxx. game: {difficulty, player (kept between levels)}.
function L.load(name, game)
  local d, err = jazz.load_level(name)
  if not d then return nil, err end
  local lvl = setmetatable(d, L)
  lvl.difficulty = game.difficulty or 1
  lvl.ms = 0
  lvl.step_n = 0
  lvl.ending = false
  lvl.end_time = 0
  lvl.events_active = {}     -- key -> event
  lvl.hits = {}              -- key -> hits taken (255: knocked away)
  lvl.etime = {}             -- key -> event time
  lvl.shots = {}
  lvl.water = F(d.water_level)
  lvl.sky = d.palette_effect == 2
  -- Signed fields, as the original reads them.
  for i = 0, 126 do
    local e = d.events[i]
    e.movement_s = s8(e.movement)
    e.magnitude_s = s8(e.magnitude)
    e.multi_a_s = s8(e.multi_a)
    e.multi_b_s = s8(e.multi_b)
    e.anims = { [0] = e.anim_left, e.anim_right, e.anim_lfinish, e.anim_rfinish, e.anim_lshoot, e.anim_rshoot }
  end
  -- Bullets: per type the four directions' sprites, speeds, gravity, ...
  lvl.bullet_set = {}
  for i = 0, 31 do
    local raw = d.bullets[i]
    local b = {}
    for k = 0, 19 do b[k] = s8(raw:byte(k + 1)) end
    b.usprite = {}
    for k = 0, 3 do b.usprite[k] = raw:byte(k + 1) end
    lvl.bullet_set[i] = b
  end
  -- Sounds: SE n is the level's sound slot n - 1, at its own rate.
  lvl.sound_ids = {}
  for i = 0, 31 do
    local s = d.sounds[i]
    if s and s.name ~= "" then lvl.sound_ids[i + 1] = jazz.sound(s.name, s.rate) end
  end
  lvl.planet = jazz.planet(("%03d"):format(d.world)) or ""
  lvl.player = game.player or Player.new(lvl, d.start_x, d.start_y)
  lvl.player.lvl = lvl
  lvl.player:reset(d.start_x, d.start_y)
  if game.checkpoint then lvl.player:reset(game.checkpoint[1], game.checkpoint[2]) end
  lvl.time_limit = (5 - lvl.difficulty) * 2 * 60 * 1000
  lvl.view_x, lvl.view_y = lvl.player:view(0, L.VIEW_H)
  lvl.energy_bar = F(64)
  lvl.ammo_shown, lvl.ammo_offset = 0, -1
  return lvl
end

-- ---- the map ---------------------------------------------------------------------

function L:mask_up(x, y) return jazz.mask_up(x, y) end
function L:mask_down(x, y) return jazz.mask_down(x, y) end
function L:spikes(x, y) return jazz.spikes(x, y) end

function L:event_at(gx, gy)
  local _, _, ev = jazz.tile(gx, gy)
  return ev or 0
end

function L:event_def(gx, gy)
  local ev = self:event_at(gx, gy)
  if ev == 0 or ev > 126 then return nil end
  return self.events[ev]
end

-- Removes a cell's event for good (collected, destroyed).
function L:clear_event(gx, gy)
  jazz.set_tile(gx, gy, nil, 0)
  self.events_active[key(gx, gy)] = nil
end

-- ---- sound ----------------------------------------------------------------------

function L:play_sound(se, pan)
  if not se or se <= 0 then return end
  local id = self.sound_ids[se]
  if id then jazz.play(id, 1.0, pan or 0) end
end

function L:play_level_sound(i) self:play_sound(self.level_sounds[i]) end

-- ---- events ------------------------------------------------------------------------

local Event = {}
Event.__index = Event

local function anim_of(lvl, def, t)
  local idx = def.anims[t] or 0
  -- No shooting animation: the normal one.
  if (t == E_LSHOOT or t == E_RSHOOT) and idx == 0 then idx = def.anims[t & 1] end
  return lvl.anims[idx & 0x7F], idx
end

function Event:set_anim(t)
  if t == self.anim_type then return end
  self.anim_type = t
  if t == E_NOANIM then self.anim = nil
  else self.anim = anim_of(self.lvl, self.def, t) end
  self:dimensions(0)
end

function Event:dimensions(frame_n)
  if self.anim_type == E_NOANIM or not self.anim then
    self.width, self.height = F32, F32
    return
  end
  local f = anim.frame(self.anim, frame_n, true)
  self.width, self.height = anim.size(self.lvl, f)
  if self.width == F1 and self.height == F1 then self.width, self.height = F32, F32 end
end

function L:spawn_event(gx, gy, ev)
  local def = self.events[ev]
  local e = setmetatable({ lvl = self, def = def, gx = gx, gy = gy, x = T(gx), y = T(gy + 1), dx = 0, dy = 0,
                           node = 0, flash_time = 0, anim_type = -1, drawn_x = T(gx), drawn_y = T(gy + 1),
                           width = F32, height = F32, frame = 0 }, Event)
  local mv = def.movement_s
  if mv == 28 then
    -- A bridge: planks that dip under Jazz.
    e.bridge = true
    e.y = T(gy) + F(def.multi_b_s)
    e:set_anim(E_LEFT)
    e.no_offset = true
    e.left_dip = def.multi_a * def.piece_size * F4
    e.right_dip = 0
  elseif mv == 2 or mv == 4 then
    e:set_anim(E_LEFT); e.only_l_offset = true
  elseif mv == 6 or mv == 7 then
    e:set_anim(E_LEFT); e.no_offset = true
  elseif mv == 21 or mv == 25 or mv == 37 or mv == 38 or mv == 40 or mv == 42 or mv == 45 or mv == 57 then
    e.anim_type = E_LEFT
    e:set_anim(E_NOANIM)
  elseif mv == 26 then
    e:set_anim(E_RIGHT); e.only_r_offset = true
  else
    e:set_anim(E_LEFT)
  end
  self.events_active[key(gx, gy)] = e
  return e
end

-- Events come to life within five tiles of the view.
function L:activate_events()
  local tx0, ty0 = FT(self.view_x) - 5, FT(self.view_y) - 5
  local tx1, ty1 = (I(self.view_x) + 320) // 32 + 5, (I(self.view_y) + L.VIEW_H) // 32 + 5
  for y = math.max(0, ty0), math.min(LH - 1, ty1 - 1) do
    for x = math.max(0, tx0), math.min(LW - 1, tx1 - 1) do
      local _, _, ev = jazz.tile(x, y)
      if ev and ev > 0 and ev < 121 and not self.events_active[key(x, y)] then
        local def = self.events[ev]
        if def.difficulty <= self.difficulty then self:spawn_event(x, y, ev) end
      end
    end
  end
end

-- Hits on a cell's event: returns hits remaining (0 destroyed, -1 can't be hit).
function L:hit_event(e, hits, source, ms)
  local k = key(e.gx, e.gy)
  local def = e.def
  local to_kill = def.strength
  local h = self.hits[k] or 0
  if to_kill == 0 or h == 255 then return -1 end
  if self.difficulty == 3 and def.modifier == 0 then to_kill = to_kill + 1 end
  if h >= to_kill then return 0 end
  if h + hits >= to_kill then
    if source and not source.take_event(source, def, e.gx, e.gy, ms) then return to_kill - h end
    self.hits[k] = hits == 255 and 255 or to_kill
    self.etime[k] = ms
  else
    self.hits[k] = h + hits
  end
  return to_kill - (self.hits[k] or 0)
end

function Event:hit(source, hits, ms)
  if self.anim_type == E_LFINISH or self.anim_type == E_RFINISH or ms < self.flash_time then return false end
  local left = self.lvl:hit_event(self, hits, source, ms)
  if left < 0 then return false end
  if left == 0 then self:destroy(ms) end
  self.flash_time = ms + L.T_FLASH
  return true
end

function Event:destroy(ms)
  self:set_anim(E_LFINISH | (self.anim_type & 1))
  self.lvl.etime[key(self.gx, self.gy)] = ms
  self.lvl:play_sound(self.def.sound)
end

function Event:overlaps(left, top, w, h)
  return self.drawn_x < left + w and self.drawn_x + self.width > left
     and self.drawn_y < top + h and self.drawn_y + self.height > top
end

-- Off the view (and its cell too) and not finishing: dropped, to come
-- back when the view returns.
function Event:off_view()
  local lvl = self.lvl
  if self.anim_type == E_LFINISH or self.anim_type == E_RFINISH then return false end
  local vx, vy = lvl.view_x, lvl.view_y
  local far = self.x < vx - fx.F192 or self.x > vx + F(320) + fx.F192 or self.y < vy - fx.F160 or self.y > vy + F(200) + fx.F160
  local cell_off = self.gx < FT(vx) - 1 or self.gx > (I(vx) + 320) // 32 + 1 or self.gy < FT(vy) - 1 or self.gy > (I(vy) + 200) // 32 + 1
  return far and cell_off
end

function Event:move(ms)
  local lvl, def, p = self.lvl, self.def, self.lvl.player
  if self.anim_type == E_LSHOOT or self.anim_type == E_RSHOOT then self.dx, self.dy = 0, 0; return end
  local mv = def.movement_s
  local ES_SLOW, ES_FAST = L.ES_SLOW, L.ES_FAST
  local at = self.anim_type
  if mv == 1 then
    self.dy = ES_FAST
  elseif mv == 2 or mv == 31 or mv == 32 then
    if at == E_LEFT then self.dx = -ES_FAST elseif at == E_RIGHT or mv ~= 2 then self.dx = ES_FAST else self.dx = 0 end
  elseif mv == 3 then
    if p.x + Player.PXO_R < self.x then self.dx = -ES_FAST
    elseif p.x + Player.PXO_L > self.x + self.width then self.dx = ES_FAST
    else self.dx = 0 end
  elseif mv == 4 or mv == 36 then
    if not lvl:mask_down(self.x + self.width // 2, self.y) then
      self.dx, self.dy = 0, ES_FAST
    else
      if at == E_LEFT then self.dx = -ES_FAST elseif at == E_RIGHT then self.dx = ES_FAST else self.dx = 0 end
      self.dy = 0
    end
  elseif mv == 6 or mv == 7 then
    local path = lvl.paths[def.multi_a]
    local len = path and #path.x + 1 or 1   -- (0-based tables)
    if path and path.x[0] then
      self.node = (self.node + fx.F1 // 2) % F(len)
      local n = I(self.node)
      local nx = T(self.gx) + F(path.x[n] or 0) - self.x
      local ny = T(self.gy) + F(path.y[n] or 0) - self.y
      self.x, self.y = self.x + nx, self.y + ny
      self.dx, self.dy = nx * 64, ny * 64
    end
    return
  elseif mv == 11 then
    if not lvl:mask_down(self.x + self.width // 2, self.y) then self.dy = ES_FAST else self.dy = 0 end
  elseif mv == 12 then
    if at == E_LEFT then self.dx = -ES_SLOW elseif at == E_RIGHT then self.dx = ES_SLOW else self.dx = 0 end
  elseif mv == 13 then
    if at == E_LEFT then self.dy = -ES_SLOW elseif at == E_RIGHT then self.dy = ES_SLOW else self.dy = 0 end
  elseif mv == 16 then
    if def.magnitude_s == 0 then self.dx = -ES_SLOW else self.dx = def.magnitude_s * ES_SLOW end
  elseif mv == 21 then
    if (lvl.hits[key(self.gx, self.gy)] or 0) >= def.strength then jazz.set_tile(self.gx, self.gy, def.multi_a) end
  elseif mv == 29 or mv == 30 then
    local length = def.piece_size * def.pieces
    local angle = (def.angle * 4 + def.magnitude_s * ms / 13) * 2 * math.pi / 1024
    local c = math.cos(angle)
    if mv == 30 then c = math.abs(c) end
    local nx = T(self.gx) + math.floor(math.sin(angle) * length * 1024) - self.x
    local ny = T(self.gy) + math.floor((c + 1) * length * 1024) - self.y
    self.x, self.y = self.x + nx, self.y + ny
    self.dx, self.dy = nx * 64, ny * 64
    return
  elseif mv == 33 then
    if p.facing and self.x + self.width < p.x then
      self.dx = ES_FAST
      if self.y + self.height < p.y + Player.PYO_TOP then self.dy = ES_SLOW
      elseif self.y > p.y then self.dy = -ES_SLOW else self.dy = 0 end
    elseif not p.facing and self.x > p.x + F32 then
      self.dx = -ES_FAST
      if self.y + self.height < p.y + Player.PYO_TOP then self.dy = ES_SLOW
      elseif self.y > p.y then self.dy = -ES_SLOW else self.dy = 0 end
    else
      self.dx, self.dy = 0, 0
    end
  elseif mv == 53 then
    if self.y > lvl.water then
      if at == E_LEFT then self.dx = -ES_SLOW elseif at == E_RIGHT then self.dx = ES_SLOW else self.dx = 0 end
    else self.dx = 0 end
  end
  local sp = math.max(1, def.speed)
  self.dx = math.tointeger(self.dx // sp) or 0
  self.dy = math.tointeger(self.dy // sp) or 0
  self.x = self.x + self.dx // 64
  self.y = self.y + self.dy // 64
end

-- One step. Returns false when the event is done with (removed).
function Event:step(ms)
  local lvl, def, p = self.lvl, self.def, self.lvl.player
  local k = key(self.gx, self.gy)
  if self:off_view() then return false end
  if self.bridge then return self:bridge_step(ms) end
  local hits = lvl.hits[k] or 0
  if hits == 255 then
    -- Knocked away (by a shield): flies off.
    self.dy = 200 * F1
    self.x = self.x + self.dx // 64
    self.y = self.y + self.dy // 64
    return true
  end
  local et = lvl.etime[k] or 0
  if et ~= 0 and (self.anim_type == E_LFINISH or self.anim_type == E_RFINISH) then
    if not self.anim then lvl:clear_event(self.gx, self.gy); return false end
    if (ms - et) // (def.anim_speed * 8) > anim.length(self.anim) then
      lvl:clear_event(self.gx, self.gy)
      return false
    end
  end
  self:move(ms)
  local at = self.anim_type
  local mv = def.movement_s
  if at == E_LEFT or at == E_RIGHT then
    if mv == 2 then
      if at == E_LEFT then
        if not lvl:mask_down(self.x, self.y + F4) or lvl:mask_down(self.x - F4, self.y - self.height // 2) then self:set_anim(E_RIGHT) end
      elseif not lvl:mask_down(self.x + self.width, self.y + F4) or lvl:mask_down(self.x + self.width + F4, self.y - self.height // 2) then
        self:set_anim(E_LEFT)
      end
    elseif mv == 3 then
      if p.x + Player.PXO_R < self.x then self:set_anim(E_LEFT)
      elseif p.x + Player.PXO_L > self.x + self.width then self:set_anim(E_RIGHT) end
    elseif mv == 4 then
      if lvl:mask_down(self.x + self.width // 2, self.y) then
        if at == E_LEFT then
          if lvl:mask_down(self.x - F4, self.y - self.height // 2 - fx.F12) then self:set_anim(E_RIGHT) end
        elseif lvl:mask_down(self.x + self.width + F4, self.y - self.height // 2 - fx.F12) then
          self:set_anim(E_LEFT)
        end
      end
    elseif mv == 6 then
      local path = lvl.paths[def.multi_a]
      local n = I(self.node)
      if n < 3 or not path or (path.x[n] or 0) <= (path.x[n - 3] or 0) then self:set_anim(E_LEFT) else self:set_anim(E_RIGHT) end
    elseif mv == 7 then
      if at == E_LEFT then if self.x < T(self.gx) then self:set_anim(E_RIGHT) end
      elseif self.x > T(self.gx) + fx.F100 then self:set_anim(E_LEFT) end
    elseif mv == 12 or mv == 31 then
      local probe = mv == 12 and F4 or 0
      if at == E_LEFT then
        if lvl:mask_down(self.x - probe, self.y - self.height // 2) then self:set_anim(E_RIGHT) end
      elseif lvl:mask_down(self.x + self.width + probe, self.y - self.height // 2) then
        self:set_anim(E_LEFT)
      end
    elseif mv == 13 then
      if at == E_LEFT then
        if lvl:mask_down(self.x + self.width // 2, self.y - self.height - F4) then self:set_anim(E_RIGHT) end
      elseif lvl:mask_down(self.x + self.width // 2, self.y + F4) then
        self:set_anim(E_LEFT)
      end
    elseif mv == 26 then
      if p:overlap(self.x, self.y - self.height, self.width, self.height) then self:set_anim(E_LEFT) else self:set_anim(E_RIGHT) end
    elseif mv == 32 then
      if self.x < T(self.gx) - def.piece_size * 16384 then self:set_anim(E_RIGHT)
      elseif self.x > T(self.gx + def.piece_size) then self:set_anim(E_LEFT) end
    elseif mv == 36 then
      if lvl:mask_down(self.x + self.width // 2, self.y) then
        if at == E_LEFT then
          if lvl:mask_down(self.x - F4, self.y - self.height // 2) or self.x - F4 < lvl.view_x then self:set_anim(E_RIGHT) end
        elseif lvl:mask_down(self.x + self.width + F4, self.y - self.height // 2) or self.x + self.width + F4 > lvl.view_x + F(320) then
          self:set_anim(E_LEFT)
        end
      end
    elseif mv == 53 then
      if self.y > lvl.water then
        if at == E_LEFT then
          if lvl:mask_down(self.x - F4, self.y - self.height // 2) then self:set_anim(E_RIGHT) end
        elseif lvl:mask_down(self.x + self.width + F4, self.y - self.height // 2) then
          self:set_anim(E_LEFT)
        end
      end
    elseif mv ~= 1 and mv ~= 11 and mv ~= 16 and mv ~= 33 and mv ~= 21 and mv ~= 29 and mv ~= 30 then
      -- Most things face Jazz.
      if p.x + Player.PXO_MID < self.x + self.width // 2 then self:set_anim(E_LEFT) else self:set_anim(E_RIGHT) end
    end
  end
  if self.anim_type == E_LFINISH or self.anim_type == E_RFINISH then return true end

  local strength = def.strength
  if strength > 0 then
    if lvl.difficulty == 3 and def.modifier == 0 then strength = strength + 1 end
    if (lvl.hits[k] or 0) >= strength then self:destroy(ms) end
  end

  -- Shooting.
  if def.bullet_period > 0 and self.anim then
    local sa = anim_of(lvl, def, E_LSHOOT | (self.anim_type & 1))
    local count = (sa and anim.length(sa) or 1) * def.anim_speed * 32
    local period = def.bullet_period * 32
    if ms % period > period - count and (self.anim_type == E_LEFT or self.anim_type == E_RIGHT) then
      self:set_anim(E_LSHOOT | (self.anim_type & 1))
      lvl.etime[k] = ms + count
      et = lvl.etime[k]
    end
  end
  et = lvl.etime[k] or 0
  if et ~= 0 and ms > et then
    if self.anim_type == E_LSHOOT or self.anim_type == E_RSHOOT then
      if def.bullet < 32 and self.anim then
        local f = anim.frame(self.anim, 0, true)
        local sx = (self.anim.shoot_x + (f and f.dx or 0)) * 4096
        local sy = (self.anim.shoot_y + (f and f.dy or 0)) * 1024
        lvl:create_bullet(nil, self.drawn_x + sx, self.drawn_y + sy, def.bullet, (self.anim_type & 1) == 1, ms)
      end
      self:set_anim(E_LEFT | (self.anim_type & 1))
    end
    lvl.etime[k] = 0
  end

  if lvl.ending then return true end
  -- Touching Jazz.
  if def.modifier == 6 then
    if self.width > 0 and self.height > 0 and p:overlap(self.drawn_x, self.drawn_y - F4, self.width - F8, F8)
        and p.y <= F4 + (F(350) // 64) + self.drawn_y
        and not lvl:mask_down(p.x + Player.PXO_MID, Player.PYO_TOP + self.drawn_y) then
      lvl:set_platform(self.gx, self.gy, self.dx // 64, self.drawn_y)
    else
      lvl:clear_player_event(self.gx, self.gy)
    end
  elseif self.width > 0 and self.height > 0 and p:overlap(self.drawn_x + F2, self.drawn_y + F2, self.width - F4, self.height - F4) then
    if lvl:touch_event(def, self.gx, self.gy, ms) then
      if (lvl.hits[k] or 0) == 255 then
        self.dx = (p.x + Player.PXO_MID > self.x + self.width // 2) and -400 * F1 or 400 * F1
        self.dy = 200 * F1
      else
        self:destroy(ms)
      end
    end
  end
  return true
end

function Event:bridge_step(ms)
  local lvl, def, p = self.lvl, self.def, self.lvl.player
  local length = def.multi_a * def.piece_size * F4
  if self.left_dip < length then self.left_dip = self.left_dip + 5120 end
  if self.left_dip > length then self.left_dip = length end
  if self.right_dip > 0 then self.right_dip = self.right_dip - 5120 end
  if self.right_dip < 0 then self.right_dip = 0 end
  local pdx = p.x + Player.PXO_MID - self.x
  local pdy
  if pdx < length // 2 then pdy = pdx // 8 else pdy = (length - pdx) // 8 end
  if p:overlap(self.x, self.y - F8 + pdy - F4, length, F8) and not lvl:mask_down(self.x + pdx, self.y - F8 + pdy - F32) then
    if pdx < self.left_dip then self.left_dip = pdx end
    if pdx > self.right_dip then self.right_dip = pdx end
    lvl:set_platform(self.gx, self.gy, 0, self.y - F8 - F1 + pdy)
  else
    lvl:clear_player_event(self.gx, self.gy)
  end
  return true
end

function Event:draw(ms)
  local lvl, def = self.lvl, self.def
  local vx, vy = lvl.view_x, lvl.view_y
  if self.bridge then return self:bridge_draw(ms) end
  if self.anim_type == E_NOANIM or not self.anim then
    self.drawn_x, self.drawn_y = self.x, self.y - F32
    self.width, self.height = F32, F32
    return
  end
  local k = key(self.gx, self.gy)
  local et = lvl.etime[k] or 0
  local n
  if self.anim_type == E_LFINISH or self.anim_type == E_RFINISH then
    n = (ms - et) // (def.anim_speed * 8)
  elseif self.anim_type == E_LSHOOT or self.anim_type == E_RSHOOT then
    n = (ms + (anim.length(self.anim) * def.anim_speed * 32) - et) // (def.anim_speed * 32)
  else
    n = ms // (def.anim_speed * 32) + self.gx + self.gy
  end
  local loop = not (self.anim_type == E_LFINISH or self.anim_type == E_RFINISH or self.anim_type == E_LSHOOT or self.anim_type == E_RSHOOT)
  local f = anim.frame(self.anim, n, loop)
  self.width, self.height = anim.size(lvl, f)
  if self.width == F1 and self.height == F1 then self.width, self.height = F32, F32 end
  local sx, sy = self.x - vx, self.y - vy
  local finishing = self.anim_type == E_LFINISH or self.anim_type == E_RFINISH
  if finishing and ((def.anims[self.anim_type] or 0) & 0x80) ~= 0 then
    -- Pieces flying apart in a half circle.
    local t = (ms - et) // 2
    local ang = t * 2 * math.pi / 1024
    local xo = math.floor(math.cos(ang) * 48 * 1024) - fx.F16
    local yo = math.floor(math.sin(ang) * 48 * 1024)
    local v = self.gx + self.gy
    local pts = { { -yo, -xo }, { yo, -xo }, { F(v % 32) - yo, -F(v % 8) - xo }, { -F(v % 16) + yo, -F(v % 16) - xo },
                  { F(v % 24) - yo, F(v % 12) - xo }, { -F(v % 48) + yo, F(v % 24) - xo } }
    for _, q in ipairs(pts) do anim.draw(lvl, self.anim, f, I(sx + q[1]), I(sy + q[2]) - self.anim.y_offset * 0) end
  else
    local offset
    local w, h = anim.size(lvl, f)
    if w == F1 and h == F1 then
      offset = -F32
    elseif self.no_offset then
      offset = 0
    else
      if self.only_l_offset and self.anim_type == E_RIGHT then
        offset = anim.offset(lvl.anims[(def.anims[E_LEFT] or 0) & 0x7F])
      elseif self.only_r_offset and self.anim_type == E_LEFT then
        offset = anim.offset(lvl.anims[(def.anims[E_RIGHT] or 0) & 0x7F])
      else
        offset = anim.offset(self.anim)
      end
      if offset == 0 then offset = -F(31) end
    end
    self.drawn_x = self.x + anim.xoffset(lvl, f) + F1
    self.drawn_y = self.y + anim.yoffset(lvl, f) + offset + F1
    local remap
    if ms < self.flash_time and ((ms // 16) & 3) ~= 0 then remap = 0 end
    anim.draw(lvl, self.anim, f, I(sx + F1), I(sy + offset + F1 - anim.offset(self.anim)), remap)
  end
  if def.strength > 0 and finishing then
    local ma = lvl.anims[lvl.misc_anims[2]]
    if ma then anim.draw(lvl, ma, anim.frame(ma, (ms - et) // 8, false), I(sx), I(sy)) end
  end
end

function Event:bridge_draw(ms)
  local lvl, def = self.lvl, self.def
  if not self.anim or ((def.anims[E_LEFT] or 0) & 0x7F) == 0 then return end
  local f = anim.frame(self.anim, ms // (def.anim_speed * 32) + self.gx + self.gy, true)
  local length = def.multi_a * def.piece_size * F4
  local step = F4 * math.max(1, def.piece_size)
  local bx = self.x - lvl.view_x
  local anchor = self.y - lvl.view_y - F10 - anim.offset(self.anim)
  local ld, rd = self.left_dip, self.right_dip
  local function dip(v) if v <= length // 2 then return v // 8 end return (length - v) // 8 end
  local c = 0
  while c < length do
    local yy
    if rd >= ld then
      local ldy, rdy = dip(ld), dip(rd)
      if c < ld then yy = ld > 0 and c * ldy // ld or 0
      elseif c < rd then yy = ldy + (c - ld) * (rdy - ldy) // math.max(1, rd - ld)
      else yy = (length - c) * rdy // math.max(1, length - rd) end
    else
      yy = 0
    end
    anim.draw(lvl, self.anim, f, I(bx + c), I(anchor + yy))
    c = c + step
  end
end

-- ---- Jazz and the events --------------------------------------------------------------

function L:set_platform(gx, gy, shift, new_y)
  local p = self.player
  p.event_type = Player.PE.PLATFORM
  p.event_x, p.event_y = gx, gy
  if (shift < 0 and not self:mask_up(p.x + Player.PXO_L + shift, p.y + Player.PYO_MID))
      or (shift > 0 and not self:mask_up(p.x + Player.PXO_R + shift, p.y + Player.PYO_MID)) then
    p.x = p.x + shift
  end
  p.y = new_y
end

function L:clear_player_event(gx, gy)
  local p = self.player
  if p.event_x == gx and p.event_y == gy then p.event_type = Player.PE.NONE end
end

-- Jazz touches an event. True if it's used up (picked up).
function L:touch_event(def, gx, gy, ms)
  local p = self.player
  local mv = def.movement_s
  if mv == 37 or mv == 38 then
    if def.multi_b_s ~= 0 then
      if def.multi_a_s > 0 then
        p.udx = def.magnitude_s < 0 and -F(240) or F(240)
        p.event_type = Player.PE.REPELUP
        p.target_y = T(gy) - F(def.multi_a_s * 3)
      else
        p.event_type = Player.PE.REPELDOWN
      end
      p.event_x, p.event_y = gx, gy
      p.dy = def.multi_a_s * -fx.F24
    else
      p.event_type = Player.PE.REPELH
      p.event_x, p.event_y = gx, gy
    end
  end
  local m = def.modifier
  if m == 0 or m == 8 then
    if mv < 37 or mv > 44 then
      if p.reaction ~= Player.PR.SHIELDED then p:hit(ms) end
      if p.reaction == Player.PR.SHIELDED then
        local e = self.events_active[key(gx, gy)]
        if e then self:hit_event(e, 255, nil, ms) end
        return true
      end
    end
  elseif m == 7 then
    -- (destructible blocks: not on touch)
  elseif m == 13 then
    if p.warp_time == 0 then
      p.warp_x, p.warp_y = def.multi_a, def.multi_b
      p.warp_time = ms + Player.T_WARP
      self.white_until = ms + Player.T_WARP
    end
  elseif m == 28 then
    local mag = def.magnitude_s
    if mag < 0 then
      if not self:mask_down(p.x + Player.PXO_L + mag * 64, p.y + Player.PYO_MID) then p.x = p.x + mag * 64 end
    elseif not self:mask_down(p.x + Player.PXO_R + mag * 64, p.y + Player.PYO_MID) then
      p.x = p.x + mag * 64
    end
  elseif m == 29 then
    p.event_type = Player.PE.SPRING
    p.event_x, p.event_y = gx, gy
    p.target_y = T(gy) + def.magnitude_s * F(21)
    self:play_sound(def.sound)
  elseif m == 31 then
    self.water = T(gy + 1)
  elseif m == 32 then
    if def.multi_b_s ~= 0 then
      p.event_type = Player.PE.FLOAT
      p.event_x, p.event_y = gx, gy
      p.target_y = T(gy) - def.multi_a_s * F(17)
    else
      p.event_type = Player.PE.FLOATH
      p.event_x, p.event_y = gx, gy
    end
  elseif m == 38 then
    p.flying = false
  elseif def.strength == 0 then
    return self:take_event(def, gx, gy, ms)
  end
  return false
end

-- Jazz takes what an event gives (a pick-up, or a kill's points).
function L:take_event(def, gx, gy, ms)
  local lvl = self.lvl or self   -- (also called as source.take_event(source, ...))
  local p = lvl.player
  local m = def.modifier
  if m == 41 or m == 8 or m == 27 then
    if m == 41 and p.energy > 0 then lvl.next_override = { def.multi_a, def.multi_b } end
    if p.energy == 0 then return false end
    lvl:finish(ms)
  elseif m == 0 or m == 7 or m == 11 then
    -- an enemy's points, a block, an item
  elseif m == 1 then
    if p.energy == 0 then return false end
    p.reaction, p.reaction_time = Player.PR.INVINCIBLE, ms + Player.PRT_INVINCIBLE
  elseif m == 2 then
    p.energy = math.min(64, p.energy + p:hit_points())
  elseif m == 3 then
    p.energy = 64
  elseif m == 4 then
    p.lives = p.lives + 1
  elseif m == 5 then
    p.jump_height = p.jump_height + F16
  elseif m == 9 then
    lvl.time_limit = lvl.time_limit + 2 * 60 * 1000
  elseif m == 10 then
    lvl.checkpoint = { gx, gy }
  elseif m == 12 then
    p.fire_speed = p.fire_speed + 1
    p.fire_time = 0
  elseif m == 15 or m == 16 or m == 17 then
    p.ammo[m - 15] = p.ammo[m - 15] + 15
    if p.ammo_type == -1 then p.ammo_type = m - 15 end
  elseif m == 18 or m == 19 or m == 20 then
    p.ammo[m - 18] = p.ammo[m - 18] + 2
    if p.ammo_type == -1 then p.ammo_type = m - 18 end
  elseif m == 26 then
    p.fast_feet_time = ms + Player.T_FASTFEET
    jazz.music_tempo(1.5)
  elseif m == 30 then
    p.ammo[4] = p.ammo[4] + 1
  elseif m == 31 then
    lvl.water = T(gy + 1)
  elseif m == 33 then
    p.shield = 1
  elseif m == 35 then
    p.flying = true
  elseif m == 36 then
    p.shield = 5
  elseif m == 37 then
    p.gem = true
  elseif m == 39 then
    p.ammo[3] = p.ammo[3] + 15
    if p.ammo_type == -1 then p.ammo_type = 3 end
  elseif m == 40 then
    p.ammo[3] = p.ammo[3] + 2
    if p.ammo_type == -1 then p.ammo_type = 3 end
  else
    return false
  end
  p.score = p.score + def.points * 10
  if m == 0 and def.strength > 0 then p.enemies = p.enemies + 1
  elseif def.points > 0 then p.items = p.items + 1 end
  return true
end

-- A bullet's source can take kills: the player (the take_event above).
local function player_source(lvl)
  return { take_event = function(_, def, gx, gy, ms) return lvl:take_event(def, gx, gy, ms) end }
end

-- TNT: everything near Jazz is hit hard.
function L:tnt(p, ms)
  local src = player_source(self)
  for _, e in pairs(self.events_active) do
    if e:overlaps(p.x - fx.F160, p.y - fx.F100, 2 * fx.F160, 2 * fx.F100) then e:hit(src, 2, ms) end
  end
  self.white_until = ms + 300
end

-- ---- bullets ----------------------------------------------------------------------------

-- type: an entry in the level's bullet table (Jazz's: ammo type + 1).
function L:create_bullet(src, x, y, btype, facing, ms)
  local set = self.bullet_set[btype]
  if not set then return end
  local dir = facing and 1 or 0
  if set[12 + dir] == 4 then
    -- A bullet that's an event (a thrown thing); not yet.
    return
  end
  if set.usprite[dir] == 0 then return end
  local function new(d)
    local b = { set = set, dir = d, x = x, y = y, time = ms + L.T_BULLET, player = src ~= nil }
    b.dx = set[4 + d] * 262144
    b.dy = set[8 + d] * 65536
    if src then
      if (d & 1) == 0 then if b.dx > 0 then b.dx = -b.dx end
      elseif b.dx < 0 then b.dx = -b.dx end
      if set[18] == 4 then b.dx = b.dx + src.dx end
    end
    b.sprite = self.sprites[set.usprite[d]]
    self.shots[#self.shots + 1] = b
  end
  new(dir)
  if set[4 + (dir | 2)] ~= 0 then new(dir | 2) end
  self:play_sound(set[19])
end

function L:step_bullets(ms)
  local keep = {}
  local p = self.player
  local src = player_source(self)
  for _, b in ipairs(self.shots) do
    local alive = ms <= b.time
    local w, h = F32, F32
    if b.sprite then local sw, sh = jazz.image_info(b.sprite); w, h = F(sw or 1), F(sh or 1) end
    if alive and not self.ending then
      if not b.player and p:overlap(b.x, b.y, w, h) and p:hit(ms) then alive = false end
      if alive and b.player then
        for _, e in pairs(self.events_active) do
          if e:overlaps(b.x, b.y, w, h) and e:hit(src, 1, ms) then alive = false; break end
        end
      end
    end
    if alive and self:mask_up(b.x, b.y) and b.set[18] ~= 4 then
      self:play_sound(b.set[17])
      alive = false
    end
    if alive then
      if b.set[18] == 4 then
        if self:mask_down(b.x, b.y - F1) then
          if b.dx < 0 then b.dir = b.dir | 1 else b.dir = b.dir & ~1 end
          b.dx, b.dy = -b.dx, 0
        end
        if self:mask_down(b.x, b.y + b.dy // 64 - F1) then
          if b.dy < 0 then b.dy = 0 else b.dy = -b.dy - math.abs(b.dx - b.set[4 + b.dir] * 262144) // 2 end
        else
          b.dy = b.dy + F32 * b.set[12]
        end
      else
        b.dy = b.dy + F32 * b.set[12]
        if b.player and math.abs(p.dx + b.dx) > math.abs(b.dx) then b.x = b.x + p.dx // 64 end
      end
      b.x = b.x + b.dx // 64
      b.y = b.y + b.dy // 64
      keep[#keep + 1] = b
    end
  end
  self.shots = keep
end

function L:draw_bullets()
  for _, b in ipairs(self.shots) do
    if b.sprite then
      local _, _, xo, yo = jazz.image_info(b.sprite)
      jazz.image(b.sprite, I(b.x - self.view_x) + (xo or 0), I(b.y - self.view_y) + (yo or 0))
    end
  end
end

-- ---- the level's course ------------------------------------------------------------------

-- The level is won: the statistics show, the time left counts into the
-- score, then the screen whites out.
function L:finish(ms)
  if self.ending then return end
  self.ending = true
  self.end_time = ms
  self.time_bonus = -1
  self.return_time = nil
end

-- One step of the end: count the time bonus into the score.
function L:step_end(ms)
  local p = self.player
  if self.time_bonus == -1 then
    local left = self.time_limit - ms
    self.time_bonus = left > 0 and (left // 60000) * 100 or 0
    local need = ({ [0] = self.enemies_easy, self.enemies_easy, self.enemies_hard, self.enemies_turbo })[self.difficulty] or 0
    self.enemy_percent = need > 0 and math.min(100, (p.enemies * 100) // need) or 0
    self.item_percent = self.items > 0 and math.min(100, (p.items * 100) // self.items) or 0
    self.perfect = (self.enemy_percent == 100 and self.item_percent == 100) and 100 or 0
  elseif self.time_bonus > 0 then
    -- (The original counts one per frame at its speed: here one per step.)
    p.score = p.score + 10
    self.time_bonus = self.time_bonus - 1
    local se = self.level_sounds[6]
    if se and se > 0 and self.sound_ids[se] and not jazz.sound_playing(self.sound_ids[se]) then self:play_sound(se) end
  end
  if self.time_bonus == 0 and not self.return_time then
    self.return_time = ms + L.T_END
    self:play_level_sound(7)
  end
end

function L:draw_stats()
  local A = require("game.assets")
  local util = require("core.util")
  local f = A.levelfont
  if not f then return end
  local rows = {
    { "time", self.time_bonus or 0, -60 }, { "enemies", self.enemy_percent or 0, -40, "%" },
    { "items", self.item_percent or 0, -20, "%" }, { "perfect", self.perfect or 0, 0 },
    { "score", self.player.score, 40 },
  }
  for _, r in ipairs(rows) do
    local y = 100 + r[3]
    jazz.text(f, r[1], 160 - 152, y)
    util.number(f, math.max(0, r[2]), 160 + 124, y)
    if r[4] then jazz.text(f, r[4], 160 + 124, y) end
  end
end

-- One step (1/64 s). inp: the controls. Returns nil, or "dead", "done",
-- "time".
function L:step(inp)
  self.step_n = self.step_n + 1
  self.ms = self.step_n * 1000 // 64
  local ms, p = self.ms, self.player
  self:activate_events()
  self:step_bullets(ms)
  p.last_input = inp
  p:control(inp, ms)
  for k, e in pairs(self.events_active) do
    if not e:step(ms) then if self.events_active[k] == e then self.events_active[k] = nil end end
  end
  p:move(ms)
  local r = p:react(ms)
  if r == "dead" then return "dead" end
  if self.ending then
    self:step_end(ms)
    if self.return_time and ms > self.return_time then return "done" end
  end
  if not self.ending and ms > self.time_limit and self.difficulty >= 2 then p:kill(ms) end
  -- The view follows Jazz, catching up when he's fast.
  local ovx, ovy = self.view_x, self.view_y
  local vx, vy = p:view(ms, L.VIEW_H)
  local speed = (math.abs(p.dx) + math.abs(p.dy)) // 16384
  local mspf = 16
  if speed > 0 and mspf < speed then
    vx = (ovx * (speed - mspf) + vx * mspf) // speed
    vy = (ovy * (speed - mspf) + vy * mspf) // speed
  end
  self.view_x = math.max(0, math.min(vx, T(LW) - F(320)))
  self.view_y = math.max(0, math.min(vy, T(LH) - F(L.VIEW_H)))
  return nil
end

-- ---- drawing -------------------------------------------------------------------------------

local ROTATIONS = {
  -- first, amount, speed (fixed colours a second), when
  { 112, 4, 32768 }, { 116, 8, 16384 }, { 124, 3, 16384 },
  { 132, 8, 16384, "not_1d2d" }, { 160, 32, -16384, "not_sky2d" },
  { 192, 32, -32768, "not_sky" }, { 224, 16, 16384, "not_sky" },
}

-- The shown palette: the level's, with its colour cycles and the sky.
function L:apply_palette(ms)
  local pal = self.palette
  jazz.palette(pal)
  local t = self.palette_effect
  for _, r in ipairs(ROTATIONS) do
    local ok = r[4] == nil or (r[4] == "not_1d2d" and t ~= 8 and t ~= 9)
      or (r[4] == "not_sky2d" and t ~= 2 and t ~= 8) or (r[4] == "not_sky" and t ~= 2)
    if ok then
      local first, amount = r[1], r[2]
      local pos = (-(ms * r[3]) // 1048576) % amount
      if pos ~= 0 then
        jazz.palette_copy(pal, first + pos, first, amount - pos)
        jazz.palette_copy(pal, first, first + amount - pos, pos)
      end
    end
  end
  if t == 8 then
    -- Parallax: an 8x8 block of colours (128..191) scrolled with the view.
    local x = (((256 * 32) - I(self.view_x)) * 128) // 1024
    local y = (((64 * 32) - I(self.view_y)) * 128) // 1024
    for c = 0, 7 do
      local row = 128 + ((c + y) % 8) * 8
      local sx = x % 8
      jazz.palette_copy(pal, row + sx, 128 + c * 8, 8 - sx)
      if sx > 0 then jazz.palette_copy(pal, row, 128 + c * 8 + 8 - sx, sx) end
    end
  elseif t == 9 then
    -- Diagonal lines (128..159) moving with the view.
    local amount = 32
    local shift = amount - 1 - (((self.view_x + self.view_y) * 512 // 1024) // 1024) % amount
    jazz.palette_copy(pal, 128 + shift, 128, amount - shift)
    if shift > 0 then jazz.palette_copy(pal, 128, 128 + amount - shift, shift) end
  end
  if self.sky then
    local position = self.view_y + (167 * 512) - F4
    local count = ((position * 512) // 2 // 1048576) % 255
    if count > 255 - 100 then
      jazz.palette_copy(self.sky_palette, count, 156, 255 - count)
      jazz.palette_copy(self.sky_palette, 0, 156 + (255 - count), count + 100 - 255)
    else
      jazz.palette_copy(self.sky_palette, count, 156, 100)
    end
  end
  -- White-in at the start, white flashes (warps, TNT).
  local white = 0
  if ms < L.T_START then white = 1 - ms / L.T_START end
  if self.white_until and ms < self.white_until then white = math.max(white, 0.7) end
  if self.return_time then white = math.max(white, 1 - (self.return_time - ms) / L.T_END) end
  jazz.flash(white)
end

function L:draw()
  local ms = self.ms
  local vx, vy = self.view_x, self.view_y
  local ivx, ivy = I(vx), I(vy)
  self:apply_palette(ms)
  jazz.clip(0, 0, 320, L.VIEW_H)
  if self.sky then
    for y = 0, L.VIEW_H - 1, 2 do jazz.rect(0, y, 320, 2, 156 + y // 2) end
    if self.sky_orb ~= 0 then
      jazz.draw_tile(self.sky_orb + (ivx & 3), (320 * 4) // 5 - (ivx & 3), ((200 - 33) * 3) // 25)
    end
  else
    jazz.clear(127)
  end
  jazz.draw_tiles(ivx, ivy, 0, ms, L.VIEW_H)
  for _, e in pairs(self.events_active) do e:draw(ms) end
  self.player:draw(vx, vy, ms)
  self:draw_bullets()
  jazz.draw_tiles(ivx, ivy, 1, ms, L.VIEW_H)
  jazz.clip()
  self:draw_panel(ms)
  if self.ending then self:draw_stats() end
end

-- The status bar: score, time, lives, world and level, ammo, energy.
function L:draw_panel(ms)
  local A = require("game.assets")
  local util = require("core.util")
  local panel = A.panel
  if not panel then return end
  local p = self.player
  local py = 200 - 33
  jazz.image(panel.bar, 0, py)
  -- The ammo picture slides in when the weapon changes.
  local at = p.ammo_type + 1
  if at ~= self.ammo_shown then self.ammo_shown, self.ammo_offset = at, F(26) end
  if self.ammo_offset > 0 then self.ammo_offset = self.ammo_offset - F1 end
  local ammo_img = panel.ammo[at + 1]
  if ammo_img then
    jazz.clip(248, py + 3, 64, 26)
    jazz.image(ammo_img, 248, py + 3 + I(math.max(0, self.ammo_offset)))
    jazz.clip()
  end
  jazz.rect(0, 199, 320, 1, 31)
  local f = panel.small_font
  util.number(f, p.score, 84, 200 - 27)
  local left = math.max(0, self.time_limit - ms)
  local mins = left // 60000
  util.number(f, mins, 116, 200 - 27)
  util.number(f, (left % 60000) // 1000, 136, 200 - 27)
  util.number(f, (left % 1000) // 100, 148, 200 - 27)
  util.number(f, math.max(0, p.lives), 124, 200 - 13)
  if self.world <= 41 then util.number(f, (self.world % 3) + 1, 184, 200 - 13)
  else util.number(f, self.world, 184, 200 - 13) end
  util.number(f, self.level + 1, 196, 200 - 13)
  if p.ammo_type == -1 then
    jazz.text(f, ":", 225, 200 - 13)
    jazz.text(f, ";", 233, 200 - 13)
  else
    local n = p.ammo[p.ammo_type] or 0
    util.number(f, ("%03d"):format(math.min(999, n)), 245, 200 - 13)
  end
  -- Energy, sliding to its value.
  local e = p.energy
  local step = 40 * 16
  if I(self.energy_bar) < e then self.energy_bar = math.min(F(e), self.energy_bar + step)
  elseif I(self.energy_bar) > e then self.energy_bar = math.max(F(e), self.energy_bar - step) end
  local w = 0
  if self.energy_bar > F1 then
    w = I(self.energy_bar) - 1
    local color
    if e <= 20 then color = 32 + (((ms // 75) * 4) & 15)
    elseif e > 51 then color = 24
    elseif e > 38 then color = 17
    elseif e > 25 then color = 80
    else color = 32 end
    jazz.rect(20, 200 - 13, w, 7, color)
  end
  jazz.rect(20 + w, 200 - 13, 64 - w, 7, 31)
end

L.E = { LEFT = E_LEFT, RIGHT = E_RIGHT, LFINISH = E_LFINISH, RFINISH = E_RFINISH, NOANIM = E_NOANIM }
return L
