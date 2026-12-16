-- Player settings, kept in settings.lua in the user's preferences folder
-- (SDL's pref path for Jackraubbit). Volumes 0..127.
local M = { music = 100, sound = 110, difficulty = 1, smooth = false, team = 1 }

M.DIFFICULTIES = { [0] = "EASY", "MEDIUM", "HARD", "TURBO" }

local FILE = "settings.lua"

function M.apply()
  jazz.music_volume(M.music / 127)
  jazz.volume(M.sound / 127)
  jazz.smooth(M.smooth)
end

function M.load()
  local src = jazz.load_file(FILE)
  if src then
    local chunk = load(src, FILE, "t", {})
    local ok, t = pcall(chunk or function() end)
    if ok and type(t) == "table" then
      for k, v in pairs(t) do if type(v) == type(M[k]) then M[k] = v end end
    end
  end
  M.music = math.max(0, math.min(127, M.music))
  M.sound = math.max(0, math.min(127, M.sound))
  if not M.DIFFICULTIES[M.difficulty] then M.difficulty = 1 end
  M.apply()
end

function M.save()
  jazz.save_file(FILE, ("return { music = %d, sound = %d, difficulty = %d, smooth = %s, team = %d }\n")
    :format(M.music, M.sound, M.difficulty, tostring(M.smooth), M.team))
end

function M.step(key, d)
  M[key] = math.max(0, math.min(127, M[key] + d))
  M.apply()
  M.save()
end

return M
