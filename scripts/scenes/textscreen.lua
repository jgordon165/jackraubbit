-- A text file from the data folder (the original's HELPME.DOC, ORDER.DOC),
-- paged with up and down. (The original's own instruction and order
-- screens are .0SC scenes, still to come.)
local scenes = require("core.scenes")
local util = require("core.util")
local A = require("game.assets")

local M = {}

function M.enter(arg)
  M.title = arg.title
  M.lines = {}
  local src = jazz.data_file(arg.file) or ""
  src = src:gsub("\r", ""):gsub("\26.*", "")
  for line in (src .. "\n"):gmatch("(.-)\n") do
    line = line:gsub("\t", "    ")
    while #line > 52 do M.lines[#M.lines + 1] = line:sub(1, 52); line = line:sub(53) end
    M.lines[#M.lines + 1] = line
  end
  if #M.lines == 0 then M.lines = { "(" .. arg.file .. " is not in the data folder)" } end
  M.top = 1
end

function M.update()
  if util.pressed("back") or util.pressed("ok") then scenes.pop(); return end
  if util.repeated("down") then M.top = math.min(math.max(1, #M.lines - 20), M.top + 1) end
  if util.repeated("up") then M.top = math.max(1, M.top - 1) end
  if util.repeated("right") then M.top = math.min(math.max(1, #M.lines - 20), M.top + 20) end
  if util.repeated("left") then M.top = math.max(1, M.top - 20) end
end

function M.draw()
  if A.menu then jazz.palette(A.menu.difficulty_palette) end
  jazz.clear(0)
  util.centre(A.fontmn2, M.title, 160, 2)
  for i = 0, 20 do
    local l = M.lines[M.top + i]
    if l then jazz.sys_text(l, 4, 18 + i * 8, 255) end
  end
end

return M
