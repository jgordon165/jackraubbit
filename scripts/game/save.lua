-- The saved game: the level reached, with lives, score and ammo, saved at
-- the start of each level (save.lua in the preferences folder).
local M = {}
local FILE = "save.lua"

function M.save(level, difficulty, p, mode)
  jazz.save_file(FILE, ("return { level = %q, difficulty = %d, lives = %d, score = %d, ammo = { [0] = %d, %d, %d, %d, %d }, fire_speed = %d, mode = %q }\n")
    :format(level, difficulty, p.lives, p.score, p.ammo[0], p.ammo[1], p.ammo[2], p.ammo[3], p.ammo[4], p.fire_speed, mode or "solo"))
end

function M.load()
  local src = jazz.load_file(FILE)
  if not src then return nil end
  local chunk = load(src, FILE, "t", {})
  local ok, t = pcall(chunk or function() end)
  if not ok or type(t) ~= "table" or type(t.level) ~= "string" or not jazz.data_has(t.level) then return nil end
  local mode = (t.mode == "team" or t.mode == "coop") and t.mode or "solo"
  return { level = t.level, difficulty = tonumber(t.difficulty) or 1, mode = mode, saved = t }
end

return M
