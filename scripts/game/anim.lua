-- The level's animations (the 128 in each level file): frames of sprites,
-- each placed by the sprite's own offset plus the frame's (x in 4-pixel
-- units), less the animation's y offset.
local fx = require("game.fixed")
local M = {}

-- The frame `n` of `a` (looping, or held on the last).
function M.frame(a, n, loop)
  local len = #a.frames
  if len == 0 then return nil end
  if loop then n = n % len else n = math.min(n, len - 1) end
  if n < 0 then n = 0 end
  return a.frames[n + 1]
end

function M.length(a) return #a.frames end

-- Draws frame `f` of animation `a` (sprites from the level) with its
-- anchor at screen pixel (x, y). remap/lut as jazz.image.
function M.draw(lvl, a, f, x, y, remap, lut)
  if not f then return end
  local id = lvl.sprites[f.sprite]
  if not id then return end
  local _, _, xo, yo = jazz.image_info(id)
  if not xo then return end
  jazz.image(id, x + xo + f.dx * 4, y + yo + f.dy - a.y_offset, 0, remap, lut)
end

-- The sprite's size (fixed), for collisions; 1x1 placeholders count as
-- one tile.
function M.size(lvl, f)
  if not f then return fx.F32, fx.F32 end
  local id = lvl.sprites[f.sprite]
  local w, h = 1, 1
  if id then w, h = jazz.image_info(id) end
  w, h = w or 1, h or 1
  return w * 1024, h * 1024
end

-- getXOffset / getYOffset: where the frame's sprite starts (fixed).
function M.xoffset(lvl, f)
  local id = f and lvl.sprites[f.sprite]
  local xo = 0
  if id then local _, _, a = jazz.image_info(id); xo = a or 0 end
  return (xo + (f and f.dx or 0) * 4 + 1) * 1024
end

function M.yoffset(lvl, f)
  local id = f and lvl.sprites[f.sprite]
  local yo = 0
  if id then local _, _, _, b = jazz.image_info(id); yo = b or 0 end
  return (yo + (f and f.dy or 0) + 1) * 1024
end

-- getOffset: -(the animation's y offset), fixed.
function M.offset(a) return -a.y_offset * 1024 end

return M
