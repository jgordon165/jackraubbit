-- Setup options: music and sound volume, smooth drawing. Saved between runs.
local scenes = require("core.scenes")
local util = require("core.util")
local settings = require("core.settings")
local A = require("game.assets")

local M = { sel = 1 }

local ITEMS = {
  { "music", function() return ("music volume  %d"):format(settings.music * 100 // 127) end,
    function(d) settings.step("music", d * 8) end },
  { "sound", function() return ("sound volume  %d"):format(settings.sound * 100 // 127) end,
    function(d) settings.step("sound", d * 8); jazz.play(jazz.sound("YUM1", 11000), 1, 0) end },
  { "fullscreen", function() return "fullscreen" end, function() jazz.fullscreen() end },
  { "back", function() return "back" end, function() scenes.pop() end },
}

function M.enter() M.sel = 1 end

function M.update()
  if util.pressed("back") then scenes.pop(); return end
  if util.repeated("up") then M.sel = (M.sel + #ITEMS - 2) % #ITEMS + 1 end
  if util.repeated("down") then M.sel = M.sel % #ITEMS + 1 end
  local it = ITEMS[M.sel]
  if util.repeated("left") then it[3](-1) end
  if util.repeated("right") then it[3](1) end
  if util.pressed("ok") and (it[1] == "back" or it[1] == "fullscreen") then util.confirm_sound(); it[3](0) end
end

function M.draw()
  if A.menu then jazz.palette(A.menu.difficulty_palette) end
  jazz.clear(0)
  util.centre(A.fontmn2, "SETUP OPTIONS", 160, 20)
  for i, it in ipairs(ITEMS) do
    jazz.text(A.fontmn2, it[2](), 60, 60 + (i - 1) * 20, nil, i == M.sel and A.HIGHLIGHT or nil)
  end
  jazz.text(A.fontmn2, "esc", 4, 200 - 12)
end

return M
