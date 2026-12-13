-- The original's shared pictures and fonts, loaded once from the data folder.
local M = {}

local loaded = false

function M.load()
  if loaded then return M end
  loaded = true
  M.menu = jazz.load_menu()
  M.panel = jazz.load_panel()
  M.fontmn1 = jazz.font("FONTMN1.0FN")   -- the big menu font (one case)
  M.fontmn2 = jazz.font("FONTMN2.0FN")   -- the menus' font
  M.fontbig = jazz.font("FONTBIG.0FN")
  M.fontiny = jazz.font("FONTINY.0FN")
  M.font2 = jazz.font("FONT2.0FN")
  M.levelfont = jazz.font("FONTS.000")   -- in-level messages
  return M
end

-- The menus' font colours (240..247), highlighted as the original does.
M.HIGHLIGHT = require("core.util").map_lut(240, 8, 114, 16)
M.DIM = require("core.util").map_lut(240, 8, 94, -16)

return M
