-- New game: the episode (with its picture), then the difficulty, as the
-- original's menus. Episodes whose first level isn't in the data folder
-- are shown dimmed and can't be picked (the shareware has the first).
local scenes = require("core.scenes")
local util = require("core.util")
local settings = require("core.settings")
local A = require("game.assets")

local M = {}

M.TITLES = { "turtle terror", "ballistic bunny", "rabbits revenge", "gene machine", "the chase is on",
             "the final clash", "outta dis world", "turtle soup", "wild wabbit", "holiday hare" }
M.TAGS = { "1", "2", "3", "4", "5", "6", "a", "b", "c", "x" }

function M.world_of(ep)   -- episode 1..10 -> its first world
  if ep <= 6 then return (ep - 1) * 3 end
  if ep <= 9 then return (ep + 3) * 3 end
  return 50
end

function M.first_level(ep) return ("LEVEL0.%03d"):format(M.world_of(ep)) end

function M.enter()
  M.stage = "episode"
  M.episode = 1
  M.exists = {}
  for ep = 1, 10 do M.exists[ep] = jazz.data_has(M.first_level(ep)) end
  M.difficulty = settings.difficulty
  M.team = settings.team or 1
  M.prev_difficulty, M.change_t = M.difficulty, 99
end

-- Moving between difficulties dissolves one face into the next.
local DISSOLVE_STEPS = 16
local function set_difficulty(d)
  util.confirm_sound()
  M.prev_difficulty = M.change_t < DISSOLVE_STEPS and M.prev_difficulty or M.difficulty
  M.difficulty = d
  M.change_t = 0
end

function M.update()
  if M.stage == "episode" then
    if util.pressed("back") then scenes.pop(); return end
    if util.repeated("up") then M.episode = (M.episode + 8) % 10 + 1 end
    if util.repeated("down") then M.episode = M.episode % 10 + 1 end
    if util.pressed("ok") and M.exists[M.episode] then
      util.confirm_sound()
      M.stage = "difficulty"
      M.change_t = 99
    end
  elseif M.stage == "difficulty" then
    if util.pressed("back") then M.stage = "episode"; return end
    M.change_t = M.change_t + 1
    if util.repeated("up") then set_difficulty((M.difficulty + 3) % 4) end
    if util.repeated("down") then set_difficulty((M.difficulty + 1) % 4) end
    if util.pressed("ok") then
      util.confirm_sound()
      settings.difficulty = M.difficulty
      settings.save()
      M.stage = "team"
    end
  else
    if util.pressed("back") then M.stage = "difficulty"; return end
    if util.repeated("up") then M.team = (M.team + #M.TEAMS - 2) % #M.TEAMS + 1; util.confirm_sound() end
    if util.repeated("down") then M.team = M.team % #M.TEAMS + 1; util.confirm_sound() end
    if util.pressed("ok") then
      util.confirm_sound()
      settings.team = M.team
      settings.save()
      scenes.switch(require("scenes.play"), { level = M.first_level(M.episode), difficulty = M.difficulty,
                                              episode = M.episode, mode = M.TEAMS[M.team][2] })
    end
  end
end

-- Who plays: Jazz alone, Jazz and Riff (tag team), or two players.
M.TEAMS = { { "jazz", "solo", "the original" }, { "jazz and riff", "team", "tag team  tab swaps  t throws" },
            { "two players", "coop", "riff on the second pad" } }

function M.draw()
  jazz.clear(0)
  local f = A.fontmn2
  if M.stage == "episode" then
    if A.menu then jazz.palette(A.menu.episode_palette) end
    jazz.text(f, "EPISODES", 160 + 48, 8)
    local pic = A.menu and A.menu.episodes[M.episode]
    if pic and M.exists[M.episode] then jazz.image(pic, 160 + 16, (200 - 110) // 2) end
    local x = 160 - 152
    for i = 1, 10 do
      local y = 100 + ((i - 1) * 16) - 92 + 12
      local lut
      if i == M.episode then
        jazz.rect(x - 2, y - 2, 160, 15, 79)
        lut = util.map_lut(240, 8, 79, -80)
      elseif not M.exists[i] then
        lut = A.DIM
      end
      jazz.text(f, M.TAGS[i], x, y, nil, lut)
      jazz.text(f, M.TITLES[i], x + 16, y, nil, lut)
    end
  elseif M.stage == "team" then
    if A.menu then jazz.palette(A.menu.difficulty_palette) end
    util.centre(f, "WHO PLAYS", 160, 100 - 92)
    for i, t in ipairs(M.TEAMS) do
      jazz.text(f, t[1], 60, 60 + (i - 1) * 30, nil, i == M.team and A.HIGHLIGHT or nil)
      jazz.text(A.fontiny or f, t[3]:upper(), 76, 60 + (i - 1) * 30 + 14)
    end
  else
    if A.menu then jazz.palette(A.menu.difficulty_palette) end
    util.centre(f, "SELECT DIFFICULTY", 160, 100 - 92)
    for i = 0, 3 do
      local lut = i == M.difficulty and A.HIGHLIGHT or nil
      jazz.text(f, settings.DIFFICULTIES[i]:lower(), 160 - 60, 100 + i * 16 - 32, nil, lut)
    end
    if A.menu then
      -- Jazz's face for each difficulty: a quarter of the picture.
      local d, pd = M.difficulty, M.prev_difficulty
      if M.change_t < DISSOLVE_STEPS and pd ~= d then
        jazz.dissolve(A.menu.difficulty, A.menu.difficulty, 160, 50, M.change_t / DISSOLVE_STEPS,
                      (pd & 1) * 160, (pd & 2) * 50, (d & 1) * 160, (d & 2) * 50, 160, 100)
      else
        jazz.clip(160, 50, 160, 100)
        jazz.image(A.menu.difficulty, 160 - (d & 1) * 160, 50 - (d & 2) * 50)
        jazz.clip()
      end
    end
  end
  jazz.text(f, "esc", 4, 200 - 12)
end

return M
