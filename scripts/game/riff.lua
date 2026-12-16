-- Riff's sprites (scripts/sprites/riff.raw and riff.lua, drawn by
-- tools/make_riff.py), loaded once into images: anims[name] = frames, each
-- { id = image, ax, ay = the anchor between his feet }.
local M = { anims = {} }

local info = require("sprites.riff")
local raw = jazz.script_file("sprites/riff.raw")
if raw then
  for name, frames in pairs(info.anims) do
    local list = {}
    for i, f in ipairs(frames) do
      list[i] = { id = jazz.sheet_image(raw, info.width, f.x, f.y, f.w, f.h, 254), ax = f.ax, ay = f.ay }
    end
    M.anims[name] = list
  end
end
M.loaded = raw ~= nil
return M
