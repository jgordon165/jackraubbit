-- Jazz in a level: the original's movement, step by step (64 steps a
-- second), in its own fixed point (game/fixed.lua). x is the left of a 32
-- pixel wide box and y the feet.
local fx = require("game.fixed")
local anim = require("game.anim")

local F1, F2, F4, F8, F10, F12 = fx.F1, fx.F2, fx.F4, fx.F8, fx.F10, fx.F12
local F16, F20, F32, F36, F64 = fx.F16, fx.F20, fx.F32, fx.F36, fx.F64
local I, F, T = fx.I, fx.F, fx.T

local P = {}

-- Some fields live in a table shared by the team (score and lives always;
-- in tag-team mode energy, ammo and rapid fire too: one bar, one
-- inventory), so whoever collects something counts for both.
local SHARED_ALWAYS = { score = true, lives = true }
P.__index = function(t, k)
  local sh = rawget(t, "shared")
  if sh and (SHARED_ALWAYS[k] or (sh.keys and sh.keys[k])) then return sh[k] end
  return P[k]
end
P.__newindex = function(t, k, v)
  local sh = rawget(t, "shared")
  if sh and (SHARED_ALWAYS[k] or (sh.keys and sh.keys[k])) then sh[k] = v else rawset(t, k, v) end
end

-- Collision box offsets.
P.PXO_MID = F16
P.PXO_L, P.PXO_ML, P.PXO_MR, P.PXO_R = F16 - F12, F16 - F8, F16 + F8, F16 + F12
P.PYO_TOP, P.PYO_MID = -F20, -F10
local PXO_MID, PXO_L, PXO_ML, PXO_MR, PXO_R = P.PXO_MID, P.PXO_L, P.PXO_ML, P.PXO_MR, P.PXO_R
local PYO_TOP, PYO_MID = P.PYO_TOP, P.PYO_MID
local PYO_JUMP = F(84)
P.PYO_JUMP = PYO_JUMP

-- Speeds (fixed pixels a second) and accelerations (a step).
local PXS_WALK, PXS_RUN = F(150), F(325)
P.PXS_WALK, P.PXS_RUN = PXS_WALK, PXS_RUN
local PYS_FALL, PYS_SINK, PYS_JUMP = F(350), F(150), -F(350)
local PXA_REVERSE, PXA_STOP, PXA_WALK, PXA_RUN = F(28), F(16), F(16), F(16)
local PYA_GRAVITY, PYA_SINK = F(36), F(16)

-- Times (game milliseconds).
P.PRT_HURT, P.PRT_HURTANIM, P.PRT_KILLED, P.PRT_INVINCIBLE, P.PRT_SHIELDED = 1000, 200, 2000, 10000, 100
P.T_FASTFEET, P.T_WARP, P.T_FIRING = 25000, 1000, 150

-- Animations (the level's player animation table).
local PA = {
  LWALK = 0, RWALK = 1, LJUMP = 2, RJUMP = 3, LSPIN = 4, RSPIN = 5, LSHOOT = 6, RSHOOT = 7,
  LCROUCH = 8, RCROUCH = 9, LFALL = 10, RFALL = 11, LHURT = 12, RHURT = 13, LLEAN = 14, RLEAN = 15,
  LBOARD = 16, RBOARD = 17, LSTAND = 18, RSTAND = 19, LBORED = 20, RBORED = 21, LEDGE = 22, REDGE = 23,
  LOOKUP = 24, LOOKDOWN = 25, LSWIM = 26, RSWIM = 27, LRUN = 28, RRUN = 29, LDIE = 30, RDIE = 31,
  LSUCK = 32, RSUCK = 33, LSTOP = 34, RSTOP = 35, RSPRING = 36, LSPRING = 37,
  GLIDE = 100, THROWN = 101,   -- Riff's own
}
P.PA = PA

-- What the player is standing in or riding.
local PE = { NONE = 0, SPRING = 1, FLOAT = 2, FLOATH = 3, PLATFORM = 4, REPELH = 5, REPELUP = 6, REPELDOWN = 7 }
P.PE = PE

-- Reactions.
local PR = { NONE = 0, HURT = 1, KILLED = 2, INVINCIBLE = 3, SHIELDED = 4 }
P.PR = PR

local function sgn_shift6(v) return v // 64 end   -- (v >> 6) for signed values

-- The characters. Jazz is the original's; Riff, his flying-squirrel
-- sidekick (sprites/riff.raw), is smaller and quicker, jumps lower and
-- glides: hold jump while falling.
P.CHARACTERS = {
  jazz = {},
  riff = {
    PXO_L = F16 - F(9), PXO_ML = F16 - F(6), PXO_MR = F16 + F(6), PXO_R = F16 + F(9),
    PYO_TOP = -F(15), PYO_MID = -F(8),
    PYO_JUMP = F(66), PXS_WALK = F(170), PXS_RUN = F(365),
    glides = true,
  },
}
P.GLIDE_FALL = F(70)            -- the fastest Riff falls while gliding

-- kind: "jazz" (default) or "riff". shared: the team's shared table (see
-- above), or nil for a new one.
function P.new(lvl, start_x, start_y, kind, shared)
  local p = setmetatable({ lvl = lvl, kind = kind or "jazz", shared = shared or { score = 0, lives = 3 } }, P)
  for k, v in pairs(P.CHARACTERS[p.kind] or {}) do rawset(p, k, v) end
  p:reset(start_x, start_y)
  local team = shared and shared.keys and shared.keys.ammo_type
  if team and shared.ammo then
    p.ammo = shared.ammo
  else
    p.ammo = { [0] = 0, 0, 0, 0, 0 }
    if team then shared.ammo = p.ammo end
    p.ammo_type = -1         -- -1 the blaster; 0..3 toaster, missiles, bouncers, ...; 4 TNT
    p.fire_speed = 0
  end
  return p
end

function P:reset(sx, sy)
  self.x, self.y = T(sx), T(sy)
  self.dx, self.dy, self.udx = 0, 0, 0
  self.event_type = PE.NONE
  self.event_x, self.event_y = 0, 0
  self.energy = 64
  self.flying = false
  self.facing = true
  self.anim_type = PA.RSTAND
  self.reaction, self.reaction_time = PR.NONE, 0
  self.jump_height = self.PYO_JUMP
  self.target_y = T(fx.LH)
  self.fast_feet_time, self.warp_time, self.fire_time, self.fire_anim_time = 0, 0, 0, 0
  self.warp_x, self.warp_y, self.look_time = 0, 0, 0
  self.shield = 0
  self.enemies, self.items = 0, 0
  self.gem = false
  self.gliding = false
  self.throw_until = 0
  self.out = false            -- co-op: out of lives, sitting the level out
end

function P:mask_down(dy)
  local l = self.lvl
  return l:mask_down(self.x + self.PXO_ML + F1, self.y + dy) or l:mask_down(self.x + self.PXO_MID, self.y + dy)
      or l:mask_down(self.x + self.PXO_MR - F1, self.y + dy)
end

function P:mask_up(dy)
  local l = self.lvl
  return l:mask_up(self.x + self.PXO_ML + F1, self.y + dy) or l:mask_up(self.x + self.PXO_MID, self.y + dy)
      or l:mask_up(self.x + self.PXO_MR - F1, self.y + dy)
end

-- Onto the ground's surface (slopes).
function P:ground()
  if self:mask_up(0) and not self:mask_up(-F4) then self.y = self.y - F4 end
  if not self:mask_up(F4) and self:mask_up(F8) then self.y = self.y + F4 end
end

function P:overlap(left, top, w, h)
  return self.x + self.PXO_R >= left and self.x + self.PXO_L < left + w and self.y >= top and self.y + self.PYO_TOP < top + h
end

function P:hit_points()
  local d = self.lvl.difficulty
  if d == 0 then return 13 elseif d == 1 then return 16 end
  return 22
end

-- Hurt by an enemy, a bullet or spikes. True if it registered.
function P:hit(ms)
  if self.reaction ~= PR.NONE then return false end
  if self.shield > 0 then
    if self.shield == 2 then self.shield = 0 else self.shield = self.shield - 1 end
    self.reaction, self.reaction_time = PR.SHIELDED, ms + P.PRT_SHIELDED
    return true
  end
  self.energy = math.max(0, self.energy - self:hit_points())
  self.lvl:play_level_sound(2)   -- hurt
  if self.energy > 0 then
    self.reaction, self.reaction_time = PR.HURT, ms + P.PRT_HURT
    if self.dx < 0 then self.dx = self.PXS_RUN else self.dx = -self.PXS_RUN end
    self.dy = PYS_JUMP
  else
    self:kill(ms)
  end
  return true
end

function P:kill(ms)
  if self.reaction ~= PR.NONE and self.reaction ~= PR.HURT then return end
  self.energy = 0
  self.lives = self.lives - 1
  self.reaction, self.reaction_time = PR.KILLED, ms + P.PRT_KILLED
end

-- The reaction running out: hurt and the like end; a death is reported
-- once its animation has played (the level restarts or the game ends).
function P:react(ms)
  if self.reaction ~= PR.NONE and ms > self.reaction_time then
    if self.reaction == PR.KILLED then return "dead" end
    self.reaction = PR.NONE
  end
  return nil
end

function P:change_ammo(t, fallback)
  if t == 3 then self.ammo_type = 4 else self.ammo_type = t end
  while self.ammo_type > -1 and (self.ammo[self.ammo_type] or 0) == 0 do
    if fallback then self.ammo_type = self.ammo_type - 1
    else self.ammo_type = ((self.ammo_type + 2) % 6) - 1 end
  end
end

-- The controls for this step: in = {left, right, up, down, jump, fire, change}.
function P:control(inp, ms)
  local lvl = self.lvl
  if self.energy == 0 then
    self.dx, self.udx = 0, 0
    if self.flying then self.dy = 0
    elseif self.dy < 0 then self.dy = self.dy + PYA_GRAVITY
    else self.dy = PYS_FALL end
    return
  end

  if self.event_type == PE.FLOATH or self.event_type == PE.REPELH then
    local ev = lvl:event_def(self.event_x, self.event_y)
    local speed = (ev and ev.magnitude_s or 0) * (self.event_type == PE.FLOATH and F10 or F(40))
    if speed < -self.PXS_WALK or speed > self.PXS_WALK then
      self.udx = speed
    elseif speed < 0 and inp.right then
      if self.udx < speed then self.udx = self.udx + PXA_REVERSE
      elseif self.udx < speed + self.PXS_WALK then self.udx = self.udx + PXA_WALK end
      if self.udx > speed + self.PXS_WALK then self.udx = speed + self.PXS_WALK end
      self.facing = true
    elseif speed > 0 and inp.left then
      if self.udx > 0 then self.udx = self.udx - PXA_REVERSE
      elseif self.udx > speed - self.PXS_WALK then self.udx = self.udx - PXA_WALK end
      if self.udx < speed - self.PXS_WALK then self.udx = speed - self.PXS_WALK end
      self.facing = false
    else
      self.udx = speed
    end
    self.event_type = PE.NONE
  elseif inp.right then
    if self.udx < 0 then self.udx = self.dx end
    if self.udx < 0 then self.udx = self.udx + PXA_REVERSE
    elseif self.udx < self.PXS_WALK then self.udx = self.udx + PXA_WALK
    elseif self.udx < self.PXS_RUN then self.udx = self.udx + PXA_RUN end
    if self.udx > self.PXS_RUN then self.udx = self.PXS_RUN end
    self.facing = true
  elseif inp.left then
    if self.udx > 0 then self.udx = self.dx end
    if self.udx > 0 then self.udx = self.udx - PXA_REVERSE
    elseif self.udx > -self.PXS_WALK then self.udx = self.udx - PXA_WALK
    elseif self.udx > -self.PXS_RUN then self.udx = self.udx - PXA_RUN end
    if self.udx < -self.PXS_RUN then self.udx = -self.PXS_RUN end
    self.facing = false
  else
    if self.udx > 0 then
      if self.udx < PXA_STOP then self.udx = 0 else self.udx = self.udx - PXA_STOP end
    elseif self.udx < 0 then
      if self.udx > -PXA_STOP then self.udx = 0 else self.udx = self.udx + PXA_STOP end
    end
  end

  local platform = self.event_type == PE.PLATFORM or self:mask_down(F4)
      or (self.dx > 0 and lvl:mask_down(self.x + self.PXO_ML, self.y + F8))
      or (self.dx < 0 and lvl:mask_down(self.x + self.PXO_MR, self.y + F8))

  if self.flying then
    if inp.up then
      if self.dy > 0 then self.dy = self.dy - PXA_REVERSE
      elseif self.dy > -self.PXS_WALK then self.dy = self.dy - PXA_WALK
      elseif self.dy > -self.PXS_RUN then self.dy = self.dy - PXA_RUN end
    elseif inp.down then
      if self.dy < 0 then self.dy = self.dy + PXA_REVERSE
      elseif self.dy < self.PXS_WALK then self.dy = self.dy + PXA_WALK
      elseif self.dy < self.PXS_RUN then self.dy = self.dy + PXA_RUN end
    else
      if self.dy > 0 then
        if self.dy < PXA_STOP then self.dy = 0 else self.dy = self.dy - PXA_STOP end
      elseif self.dy < 0 then
        if self.dy > -PXA_STOP then self.dy = 0 else self.dy = self.dy + PXA_STOP end
      end
    end
    if self.event_type == PE.SPRING then
      local ev = lvl:event_def(self.event_x, self.event_y)
      self.dy = (ev and ev.multi_a or 0) * -F20
    elseif self.event_type == PE.FLOAT then
      self.dy = PYS_JUMP
    end
    self.dy = math.max(-self.PXS_RUN, math.min(self.PXS_RUN, self.dy))
  elseif self.y + self.PYO_MID > lvl.water + F8 then
    -- Swimming.
    if inp.jump then
      if self.dy > 0 then self.dy = self.dy - PXA_REVERSE
      elseif self.dy > -self.PXS_WALK then self.dy = self.dy - PXA_WALK
      elseif self.dy > -self.PXS_RUN then self.dy = self.dy - PXA_RUN end
      if not lvl:mask_up(self.x + self.PXO_MID, self.y - F36) then
        self.target_y = self.y - self.jump_height
        if self.dx < 0 then self.target_y = self.target_y + self.dx // 16
        elseif self.dx > 0 then self.target_y = self.target_y - self.dx // 16 end
        self.event_type = PE.NONE
      end
    elseif inp.down then
      if self.dy < 0 then self.dy = self.dy + PXA_REVERSE
      elseif self.dy < self.PXS_WALK then self.dy = self.dy + PXA_WALK
      elseif self.dy < self.PXS_RUN then self.dy = self.dy + PXA_RUN end
    else
      self.dy = math.min(self.dy + PYA_SINK, PYS_SINK)
    end
    self.dy = math.max(-self.PXS_RUN, math.min(self.PXS_RUN, self.dy))
  else
    if platform and inp.jump and not lvl:mask_up(self.x + self.PXO_MID, self.y - F36) then
      -- A jump: the faster Jazz runs, the higher he goes.
      self.target_y = self.y - self.jump_height
      if self.dx < 0 then self.target_y = self.target_y + self.dx // 8
      elseif self.dx > 0 then self.target_y = self.target_y - self.dx // 8 end
      self.event_type = PE.NONE
      lvl:play_level_sound(1)   -- jump
    elseif (self.event_type == PE.NONE or self.event_type == PE.PLATFORM) and not inp.jump and ms >= self.throw_until then
      self.target_y = T(fx.LH)
    end
    if self.event_type == PE.FLOAT and inp.down then
      self.dy = PYS_FALL
    elseif self.y >= self.target_y then
      if self.event_type == PE.FLOAT and self.dy > PYS_JUMP then
        self.dy = self.dy - (F16 + F8)
      else
        self.dy = (self.target_y - self.y - F64) * 4
      end
      if self.event_type == PE.SPRING or self.event_type == PE.REPELUP then
        local ev = lvl:event_def(self.event_x, self.event_y)
        local speed = (ev and ev.multi_a or 0) * -F20
        if speed >= 0 then speed = PYS_JUMP end
        if self.dy < speed then self.dy = speed end
      end
      if self.event_type == PE.NONE and self.dy < PYS_JUMP then self.dy = PYS_JUMP end
    elseif self.event_type ~= PE.PLATFORM then
      if self.dy < 0 then self.dy = self.dy + PYA_GRAVITY else self.dy = PYS_FALL end
    end
    -- Riff glides: jump held while falling.
    self.gliding = false
    if self.glides and inp.jump and not platform and self.dy > P.GLIDE_FALL and self.event_type ~= PE.PLATFORM then
      self.dy = P.GLIDE_FALL
      self.gliding = true
    end
    if self.dy > 0 and self.event_type == PE.PLATFORM then self.dy = 0 end
    if platform and self.look_time == 0 then
      if inp.up then self.look_time = -ms
      elseif inp.down then self.look_time = ms end
    end
    if not platform or (not inp.up and self.look_time < 0) or (not inp.down and self.look_time > 0) then
      self.look_time = 0
    end
  end

  if self.target_y < self.y and self:mask_up(self.PYO_TOP - F4) then
    self.target_y = T(fx.LH)
    if self.dy < 0 then self.dy = 0 end
    if self.event_type ~= PE.PLATFORM then self.event_type = PE.NONE end
  end

  -- Firing.
  if inp.fire then
    if ms > self.fire_time then
      if self.ammo_type == 4 then
        lvl:tnt(self, ms)
      else
        self.anim_type = self.facing and PA.RSHOOT or PA.LSHOOT
        local a = lvl.anims[lvl.player_anims[self.anim_type]]
        local f = anim.frame(a, ms // 75, true)
        local sx = (a.shoot_x + (f and f.dx or 0)) * 4 * 1024
        lvl:create_bullet(self, self.x + sx, self.y - F(self.look_time ~= 0 and 5 or 10), self.ammo_type + 1, self.facing, ms)
      end
      if self.fire_speed > 0 then
        self.fire_time = ms + 1000 // self.fire_speed
        self.fire_anim_time = ms + 1000
      else
        self.fire_time = math.maxinteger
        self.fire_anim_time = ms + P.T_FIRING
      end
      if self.ammo_type ~= -1 then self.ammo[self.ammo_type] = self.ammo[self.ammo_type] - 1 end
      while (self.ammo_type > -1 and self.ammo[self.ammo_type] == 0) or self.ammo_type == 4 do
        self.ammo_type = self.ammo_type - 1
      end
    end
  else
    self.fire_time = 0
  end
  if inp.change then self:change_ammo(((self.ammo_type + 2) % 6) - 1) end
end

-- Moves as far as the scenery allows.
function P:move(ms)
  local lvl = self.lvl
  local grounded = false
  if self.warp_time ~= 0 and ms > self.warp_time then
    self.x, self.y = T(self.warp_x), T(self.warp_y + 1)
    self.warp_time = 0
  end
  local pdx, pdy
  if self.fast_feet_time > ms then
    pdx, pdy = (self.udx * 3) // 128, (self.dy * 3) // 128
    if self.fast_feet_time - ms < P.T_FASTFEET // 4 then jazz.music_tempo(1.0) end
  else
    pdx, pdy = sgn_shift6(self.udx), sgn_shift6(self.dy)
  end

  if pdy < 0 then
    local count = (-pdy) // 4096
    while count > 0 do
      if self:mask_up(self.PYO_TOP - F4) then
        self.y = self.y & ~4095
        self.dy = 0
        break
      end
      self.y = self.y - F4
      count = count - 1
    end
    pdy = (-pdy) & 4095
    if self:mask_up(self.PYO_TOP - pdy) then
      self.y = self.y & ~4095
      self.dy = 0
    else
      self.y = self.y - pdy
    end
  else
    if pdy > 0 then
      local count = pdy // 4096
      while count > 0 do
        if self:mask_down(F4) then
          self.y = self.y | 4095
          self.dy = 0
          break
        end
        self.y = self.y + F4
        count = count - 1
      end
      pdy = pdy & 4095
      if self:mask_down(pdy) then
        self.y = self.y | 4095
        self.dy = 0
      else
        self.y = self.y + pdy
      end
    end
    if not self.flying then
      if self:mask_down(0) then
        if self.y >= 4096 then self.y = (self.y - 4096) | 4095 end
        grounded = true
      elseif self:mask_down(1) then
        grounded = true
      end
    end
  end

  self.dx = self.udx
  if pdx < 0 then
    local count = (-pdx) // 4096
    while count > 0 do
      if lvl:mask_up(self.x + self.PXO_L - F4, self.y + self.PYO_MID) then
        self.x = self.x & ~4095
        self.dx = 0
        if self.udx < -self.PXS_RUN then self.udx = -self.PXS_RUN end
        break
      end
      self.x = self.x - F4
      count = count - 1
      if grounded then self:ground() end
    end
    pdx = (-pdx) & 4095
    if lvl:mask_up(self.x + self.PXO_L - pdx, self.y + self.PYO_MID) then
      self.x = self.x & ~4095
      self.dx = 0
      if self.udx < -self.PXS_RUN then self.udx = -self.PXS_RUN end
    else
      self.x = self.x - pdx
    end
    if grounded then self:ground() end
  elseif pdx > 0 then
    local count = pdx // 4096
    while count > 0 do
      if lvl:mask_up(self.x + self.PXO_R + F4, self.y + self.PYO_MID) then
        self.x = self.x | 4095
        self.dx = 0
        if self.udx > self.PXS_RUN then self.udx = self.PXS_RUN end
        break
      end
      self.x = self.x + F4
      count = count - 1
      if grounded then self:ground() end
    end
    pdx = pdx & 4095
    if lvl:mask_up(self.x + self.PXO_R + pdx, self.y + self.PYO_MID) then
      self.x = self.x | 4095
      self.dx = 0
      if self.udx > self.PXS_RUN then self.udx = self.PXS_RUN end
    else
      self.x = self.x + pdx
    end
    if grounded then self:ground() end
  end

  if self.y <= self.target_y then
    self.target_y = T(fx.LH)
    if self.event_type ~= PE.PLATFORM and self.event_type ~= PE.FLOATH and self.event_type ~= PE.REPELH then
      self.event_type = PE.NONE
    end
  end

  if not lvl.ending then
    if self.y + F4 > T(fx.LH) then self:kill(ms) end
    if lvl:spikes(self.x + self.PXO_MID, self.y + self.PYO_TOP - F4) or lvl:spikes(self.x + self.PXO_MID, self.y + F4)
        or lvl:spikes(self.x + self.PXO_L - F4, self.y + self.PYO_MID) or lvl:spikes(self.x + self.PXO_R + F4, self.y + self.PYO_MID) then
      self:hit(ms)
    end
  end

  self:pick_anim(ms)
end

function P:pick_anim(ms)
  local lvl, f = self.lvl, self.facing
  local inp = self.last_input or {}
  if self.energy == 0 then
    self.anim_type = f and PA.RDIE or PA.LDIE
  elseif self.reaction == PR.HURT and self.reaction_time - ms > P.PRT_HURT - P.PRT_HURTANIM then
    self.anim_type = f and PA.RHURT or PA.LHURT
  elseif self.y + self.PYO_MID > lvl.water + F8 then
    self.anim_type = f and PA.RSWIM or PA.LSWIM
  elseif self.flying then
    self.anim_type = f and PA.RBOARD or PA.LBOARD
  elseif ms < self.throw_until and self.dy < 0 then
    self.anim_type = PA.THROWN
  elseif self.gliding then
    self.anim_type = PA.GLIDE
  elseif self.dy < 0 then
    if self.event_type == PE.SPRING then self.anim_type = f and PA.RSPRING or PA.LSPRING
    else self.anim_type = f and PA.RJUMP or PA.LJUMP end
  elseif self:mask_down(F4) or self.event_type == PE.PLATFORM then
    if self.udx ~= 0 then
      if self.udx <= -self.PXS_RUN then self.anim_type = PA.LRUN
      elseif self.udx >= self.PXS_RUN then self.anim_type = PA.RRUN
      elseif self.udx < 0 and f then self.anim_type = PA.LSTOP
      elseif self.udx > 0 and not f then self.anim_type = PA.RSTOP
      else self.anim_type = f and PA.RWALK or PA.LWALK end
    elseif inp.fire and ms < self.fire_anim_time then
      self.anim_type = f and PA.RSHOOT or PA.LSHOOT
    elseif self.look_time < 0 and ms > 1000 - self.look_time then
      self.anim_type = PA.LOOKUP
    elseif self.look_time > 0 then
      if ms < 1000 + self.look_time then self.anim_type = f and PA.RCROUCH or PA.LCROUCH
      else self.anim_type = PA.LOOKDOWN end
    elseif not lvl:mask_down(self.x + self.PXO_ML, self.y + F20) and not lvl:mask_down(self.x + self.PXO_L, self.y + F2)
        and self.event_type ~= PE.PLATFORM then
      self.anim_type = f and PA.RSTAND or PA.LEDGE
    elseif not lvl:mask_down(self.x + self.PXO_MR, self.y + F20) and not lvl:mask_down(self.x + self.PXO_R, self.y + F2)
        and self.event_type ~= PE.PLATFORM then
      self.anim_type = f and PA.REDGE or PA.LSTAND
    else
      self.anim_type = f and PA.RSTAND or PA.LSTAND
    end
  else
    self.anim_type = f and PA.RFALL or PA.LFALL
  end
end

-- Where the view goes: Jazz a little left of centre, above the panel; up or
-- down when he's been looking that way for a second.
function P:view(ms, view_h)
  local vx = self.x + F8 - F(320) // 2
  local vy = self.y - fx.F24 - F(view_h) // 2
  if self.look_time > 0 and ms > 1000 + self.look_time then
    if ms < 2000 + self.look_time then vy = vy + 64 * (ms - (1000 + self.look_time)) else vy = vy + F64 end
  elseif self.look_time < 0 and ms > 1000 - self.look_time then
    if ms < 2000 - self.look_time then vy = vy - 64 * (ms - (1000 - self.look_time)) else vy = vy - F64 end
  end
  return vx, vy
end

-- Riff's own animations, by the original's player animation numbers.
local RIFF_ANIMS = {
  [PA.LWALK] = "walk", [PA.RWALK] = "walk", [PA.LJUMP] = "jump", [PA.RJUMP] = "jump",
  [PA.LSPIN] = "jump", [PA.RSPIN] = "jump", [PA.LSHOOT] = "shoot", [PA.RSHOOT] = "shoot",
  [PA.LCROUCH] = "crouch", [PA.RCROUCH] = "crouch", [PA.LFALL] = "fall", [PA.RFALL] = "fall",
  [PA.LHURT] = "hurt", [PA.RHURT] = "hurt", [PA.LBOARD] = "glide", [PA.RBOARD] = "glide",
  [PA.LSTAND] = "stand", [PA.RSTAND] = "stand", [PA.LEDGE] = "stand", [PA.REDGE] = "stand",
  [PA.LBORED] = "cheer", [PA.RBORED] = "cheer", [PA.LOOKUP] = "lookup", [PA.LOOKDOWN] = "crouch",
  [PA.LSWIM] = "swim", [PA.RSWIM] = "swim", [PA.LRUN] = "run", [PA.RRUN] = "run",
  [PA.LDIE] = "die", [PA.RDIE] = "die", [PA.LSTOP] = "walk", [PA.RSTOP] = "walk",
  [PA.LSPRING] = "spring", [PA.RSPRING] = "spring", [PA.LLEAN] = "stand", [PA.RLEAN] = "stand",
  [PA.LSUCK] = "hurt", [PA.RSUCK] = "hurt", [PA.GLIDE] = "glide", [PA.THROWN] = "thrown",
}
local RIFF_SPEED = { stand = 160, cheer = 200, walk = 75, run = 60, glide = 120, swim = 110, die = 120, thrown = 50, shoot = 90 }

local function riff_draw(self, sx, sy, ms, remap)
  local riff = require("game.riff")
  local name = RIFF_ANIMS[self.anim_type] or "stand"
  local frames = riff.anims[name]
  if not frames then return end
  local n
  if self.reaction == PR.KILLED then n = math.min(#frames - 1, (ms + P.PRT_KILLED - self.reaction_time) // 120)
  else n = (ms // (RIFF_SPEED[name] or 100)) % #frames end
  local f = frames[n + 1]
  local w, h = jazz.image_info(f.id)
  if not w then return end
  local ax = self.facing and f.ax or (w - 1 - f.ax)
  jazz.image(f.id, sx + 16 - ax, sy - f.ay + 1, self.facing and 0 or 1, remap)
end

function P:draw(vx, vy, ms)
  local lvl = self.lvl
  if self.kind == "riff" then
    local remap
    if (self.reaction == PR.HURT or self.reaction == PR.INVINCIBLE and self.blink) and ((ms // 30) & 3) == 0 then remap = 36 end
    local sx, sy = I(self.x - vx), I(self.y - vy)
    if self.fast_feet_time > ms then riff_draw(self, sx - I(self.dx // 64), sy, ms, remap) end
    riff_draw(self, sx, sy, ms, remap)
    return
  end
  local frame
  if self.reaction == PR.KILLED then frame = (ms + P.PRT_KILLED - self.reaction_time) // 75
  else frame = ms // 75 end
  local at = self.anim_type
  if at == PA.GLIDE or at == PA.THROWN then at = self.facing and PA.RJUMP or PA.LJUMP end
  local a = lvl.anims[lvl.player_anims[at]]
  if not a then return end
  local f = anim.frame(a, frame, self.reaction ~= PR.KILLED)
  local remap
  if (self.reaction == PR.HURT or self.reaction == PR.INVINCIBLE and self.blink) and ((ms // 30) & 3) == 0 then remap = 36 end
  local sx, sy = I(self.x - vx), I(self.y - vy)
  if self.fast_feet_time > ms then anim.draw(lvl, a, f, sx - I(self.dx // 64), sy, remap) end
  anim.draw(lvl, a, f, sx, sy, remap)
end

return P
