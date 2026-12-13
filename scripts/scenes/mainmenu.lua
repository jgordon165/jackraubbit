-- The original's main menu: its picture, with the chosen entry lit from the
-- highlight picture, over MENUSNG.PSM.
local scenes = require("core.scenes")
local util = require("core.util")
local A = require("game.assets")
local cutscene = require("scenes.cutscene")

local M = {}

-- Where each entry sits in the picture (new game, load game, instructions,
-- setup options, order info, exit game).
M.OPTIONS = {
  { 92, 35, 136, 22 }, { 92, 57, 140, 22 }, { 88, 83, 144, 22 },
  { 86, 109, 150, 23 }, { 82, 137, 156, 26 }, { 78, 166, 166, 29 },
}

M.option = 1

function M.enter()
  A.load()
  if A.menu then jazz.palette(A.menu.palette) end
  jazz.flash(0)
  jazz.fade(1)
  jazz.music("MENUSNG.PSM")
  M.message, M.message_t = nil, 0
end

local function say(s) M.message, M.message_t = s, 140 end

function M.select(i)
  util.confirm_sound()
  if i == 1 then
    scenes.push(require("scenes.newgame"))
  elseif i == 2 then
    local save = require("game.save")
    local s = save.load()
    if s then
      scenes.switch(require("scenes.play"), s)
    else
      say("NO SAVED GAME")
    end
  elseif i == 3 then
    if not cutscene.play("INSTRUCT.0SC", nil, true) then
      scenes.push(require("scenes.textscreen"), { title = "INSTRUCTIONS", file = "HELPME.DOC" })
    end
  elseif i == 4 then
    scenes.push(require("scenes.options"))
  elseif i == 5 then
    if not cutscene.play("ORDER.0SC", nil, true) then
      scenes.push(require("scenes.textscreen"), { title = "ORDER INFO", file = "ORDER.DOC" })
    end
  elseif i == 6 then
    -- The original's goodbye screen, then out.
    if jazz.can_exit() then cutscene.play("END.0SC", function() jazz.quit() end, true) end
  end
end

function M.update()
  jazz.music("MENUSNG.PSM")   -- (back from a scene that changed it)
  jazz.fade(1)
  if M.message_t > 0 then M.message_t = M.message_t - 1 end
  if util.repeated("up") then M.option = (M.option + 4) % 6 + 1 end
  if util.repeated("down") then M.option = M.option % 6 + 1 end
  if util.pressed("menu") then M.option = 6 end
  local mx, my, _, _, moved = jazz.mouse()
  for i, r in ipairs(M.OPTIONS) do
    if mx >= r[1] and mx < r[1] + r[3] and my >= r[2] and my < r[2] + r[4] then
      if moved then M.option = i end
      if jazz.pressed("mouse_left") then M.option = i; M.select(i); return end
    end
  end
  if util.pressed("ok") then M.select(M.option) end
end

function M.draw()
  if A.menu then jazz.palette(A.menu.palette) end
  jazz.clear(0)
  if not A.menu then return end
  jazz.image(A.menu.background, 0, 0)
  local r = M.OPTIONS[M.option]
  jazz.clip(r[1], r[2], r[3], r[4])
  jazz.image(A.menu.highlight, 0, 0)
  jazz.clip()
  if M.message and M.message_t > 0 then
    jazz.rect(60, 92, 200, 16, 0)
    util.centre(A.fontmn2, M.message, 160, 95)
  end
end

return M
