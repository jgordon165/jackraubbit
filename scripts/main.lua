-- Jackraubbit entry point. The engine calls init(), then update() at
-- jazz.tick_rate() Hz (the original's 64 steps a second) and draw() after.
local scenes = require("core.scenes")

function init()
  jazz.tick_rate(64)
  if JR_SELFTEST then return end
  require("core.settings").load()
  if not jazz.have_data() then
    scenes.switch(require("scenes.nodata"))
  elseif JR_LEVEL or JR_AUTOPLAY then
    -- Straight into a level (--level LEVEL0.000; --autoplay runs right and jumps).
    scenes.switch(require("scenes.play"), { level = JR_LEVEL or "LEVEL0.000", difficulty = 1, autoplay = JR_AUTOPLAY })
  else
    -- The original's intro (STARTUP.0SC), then the main menu.
    require("scenes.cutscene").play("STARTUP.0SC", function() scenes.switch(require("scenes.mainmenu")) end)
  end
end

-- JR_SHOT="n:path[,n:path...]": screenshots after update n (tests, CI).
local shots, updates = {}, 0
for n, path in (os.getenv("JR_SHOT") or ""):gmatch("(%d+):([^,]+)") do shots[tonumber(n)] = path end

function update()
  updates = updates + 1
  if jazz.pressed("F11") then jazz.fullscreen() end
  if jazz.pressed("F12") then
    local name = ("jackraubbit_%d.bmp"):format(jazz.millis())
    if jazz.screenshot(name) then io.stderr:write("saved ", name, "\n") end
  end
  scenes.update()
end

function draw()
  scenes.draw()
  if shots[updates] then jazz.screenshot(shots[updates]); shots[updates] = nil end
end

-- `jackraubbit --selftest`: pure-Lua checks that need no game data.
function selftest()
  local util = require("core.util")
  assert(util.clamp(5, 0, 3) == 3)
  local lut = util.map_lut(240, 8, 114, 16)
  assert(#lut == 256 and lut:byte(241) == 114 and lut:byte(242) == 116 and lut:byte(1) == 0)
  local fx = require("game.fixed")
  assert(fx.I(-1) == -1 and fx.FT(fx.T(3) + 5) == 3)
  local s = require("core.scenes")
  local log = {}
  s.switch({ enter = function() log[#log + 1] = "a" end })
  s.push({ enter = function() log[#log + 1] = "b" end, leave = function() log[#log + 1] = "-b" end })
  s.pop()
  assert(table.concat(log, ",") == "a,b,-b")
  local ng = require("scenes.newgame")
  assert(ng.first_level(1) == "LEVEL0.000" and ng.first_level(2) == "LEVEL0.003" and ng.first_level(7) == "LEVEL0.030")
  local anim = require("game.anim")
  local a = { frames = { { sprite = 1, dx = 0, dy = 0 }, { sprite = 2, dx = 0, dy = 0 } }, y_offset = 0 }
  assert(anim.frame(a, 3, true).sprite == 2 and anim.frame(a, 9, false).sprite == 2)
  -- Jazz on flat ground: walks right, stays on the floor, jumps and lands.
  local Player = require("game.player")
  local floor = fx.T(10)
  local lvl = {
    difficulty = 1, water = fx.T(1000), ending = false,
    mask_up = function(_, _, y) return y >= floor end,
    mask_down = function(_, _, y) return y >= floor end,
    spikes = function() return false end,
    play_level_sound = function() end,
    event_def = function() return nil end,
    create_bullet = function() end,
  }
  local p = Player.new(lvl, 5, 10)
  p.y = floor - 1
  for i = 1, 64 do p:control({ right = true }, i * 16); p:move(i * 16) end
  assert(p.x > fx.T(5) + fx.F(32), "walked right")
  assert(p.y < floor and p.y > floor - fx.F(2), "still on the floor")
  local y0 = p.y
  p:control({ jump = true }, 2000); p:move(2000)
  local top = p.y
  for i = 1, 30 do p:control({ jump = true }, 2000 + i * 16); p:move(2000 + i * 16); top = math.min(top, p.y) end
  assert(top < y0 - fx.F(40), "jumped")
  for i = 1, 200 do p:control({}, 3000 + i * 16); p:move(3000 + i * 16) end
  assert(p.y < floor and p.y > floor - fx.F(2), "landed")
  -- Riff: jumps lower than Jazz, glides (falls slowly with jump held).
  local function top_of_jump(kind)
    local q = Player.new(lvl, 5, 10, kind)
    q.y = floor - 1
    q:control({ jump = true }, 4000); q:move(4000)
    local t = q.y
    for i = 1, 40 do q:control({ jump = true }, 4000 + i * 16); q:move(4000 + i * 16); t = math.min(t, q.y) end
    return floor - t, q
  end
  local jh = top_of_jump("jazz")
  local rh, r = top_of_jump("riff")
  assert(rh < jh and rh > fx.F(30), "riff jumps lower")
  r.y = fx.T(4)
  for i = 1, 20 do r:control({ jump = true }, 6000 + i * 16); r:move(6000 + i * 16) end
  assert(r.gliding and r.dy <= Player.GLIDE_FALL, "riff glides")
  -- Shared team stats.
  local shared = { score = 0, lives = 3, keys = { energy = true } }
  local a1, a2 = Player.new(lvl, 5, 10, "jazz", shared), Player.new(lvl, 5, 10, "riff", shared)
  a1.score = a1.score + 50; a2.energy = 10
  assert(a2.score == 50 and a1.energy == 10 and rawget(a1, "score") == nil, "shared stats")
  -- Hurt: energy drops; a fifth hit on easy... four on medium kill.
  for i = 1, 4 do p.reaction = 0; p:hit(5000 + i) end
  assert(p.energy == 0 and p.reaction == Player.PR.KILLED and p.lives == 2)
  return true
end
