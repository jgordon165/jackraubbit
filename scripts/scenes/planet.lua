-- "Now approaching": the world's planet (PLANET.xxx) growing out of the dark
-- before its first level, then rushing past. Any key skips it.
-- arg: { planet = load_planet's table, after = function() ... end }
local util = require("core.util")
local A = require("game.assets")

local M = {}

function M.enter(arg)
  A.load()
  M.p = arg.planet
  M.after = arg.after
  M.ms = 0
  jazz.music_stop()
  jazz.palette(M.p.palette)
  jazz.fade(1)
  jazz.flash(0)
end

function M.update()
  M.ms = M.ms + 1000 / 64
  -- (Keys only after a moment, and not jump or fire: see cutscene.lua.)
  if (M.ms > 600 and (util.pressed("leave") or util.pressed("advance"))) or M.ms >= 4096 + 256 then
    M.after()
  end
end

function M.draw()
  jazz.clear(0)
  local t = M.ms
  local scale
  if t < 2048 then scale = t / 1024
  elseif t < 4096 then scale = 2
  else scale = (t - 4096) * 32 / 1024 + 2 end
  jazz.image_scaled(M.p.image, 160, 100, scale)
  util.centre(A.fontmn1, "now approaching", 160, 2)
  local _, h = jazz.text_size(A.fontmn1, "A")
  util.centre(A.fontmn1, M.p.name:lower(), 160, 200 - 2 - h)
end

return M
