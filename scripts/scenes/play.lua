-- Playing: "LOADING <planet> LEVEL ONE", then the level, one step every
-- 1/64 s. Losing every life ends the game; finishing a level goes to the
-- next one the level names (99: the end of the episode).
-- arg: { level = "LEVEL0.000", difficulty = 0..3 [, saved = save.lua's table] }
local scenes = require("core.scenes")
local util = require("core.util")
local settings = require("core.settings")
local A = require("game.assets")
local Level = require("game.level")
local Player = require("game.player")
local save = require("game.save")
local cutscene = require("scenes.cutscene")

local M = {}

local LEVEL_NAMES = { [0] = " LEVEL ONE", " LEVEL TWO", " SECRET LEVEL" }

local function level_title(name)
  local lnum = tonumber(name:sub(6, 6)) or 0
  local planet = jazz.planet(name:sub(-3)) or "CUSTOM"
  return planet .. (LEVEL_NAMES[lnum] or " LEVEL")
end

function M.enter(arg)
  A.load()
  -- mode: "solo" (Jazz), "team" (Jazz and Riff, tag team) or "coop" (two players).
  M.game = { difficulty = arg.difficulty or settings.difficulty, episode = arg.episode, mode = arg.mode or "solo" }
  jazz.pad_keys_first_only(M.game.mode == "coop")
  M.level_name = arg.level
  M.lvl = nil
  M.paused = false
  M.menu = nil
  M.state = "loading"
  M.t = 0
  M.autoplay = arg.autoplay
  if arg.saved then
    local s = arg.saved
    M.restore = s
  end
  jazz.music_stop()
end

function M.leave()
  jazz.pad_keys_first_only(false)
  jazz.music_tempo(1.0)
  jazz.flash(0)
end

-- Loads the level (the loading screen has been shown).
function M.start_level()
  local lvl, err = Level.load(M.level_name, M.game)
  if not lvl then error(err) end
  M.lvl = lvl
  local p = lvl.party.jazz
  if M.restore then
    local s = M.restore
    p.lives, p.score, p.fire_speed = s.lives or 3, s.score or 0, s.fire_speed or 0
    if type(s.ammo) == "table" then for i = 0, 4 do p.ammo[i] = tonumber(s.ammo[i]) or 0 end end
    M.restore = nil
  end
  if not M.game.checkpoint then save.save(M.level_name, M.game.difficulty, p, lvl.mode) end
  if not M.game.episode then M.game.episode = lvl.world < 18 and lvl.world // 3 + 1 or 1 end
  M.state = "approach"
  -- A new world: "now approaching" its planet first.
  local pl = not M.autoplay and jazz.load_planet(("%03d"):format(lvl.world))
  if pl and pl.id ~= M.game.planet_id then
    M.game.planet_id = pl.id
    scenes.push(require("scenes.planet"), { planet = pl, after = function() scenes.pop(); M.begin() end })
  else
    M.begin()
  end
end

function M.begin()
  local lvl = M.lvl
  jazz.palette(lvl.palette)
  jazz.music(lvl.music)
  jazz.music_tempo(1.0)
  M.state = "play"
end

-- The episode is over: its ending scene (ENDE<n>.0SC), then "well done".
function M.episode_end()
  M.state = "ending"
  jazz.music_stop()
  cutscene.play(("ENDE%d.0SC"):format(M.game.episode or 1), function()
    scenes.pop()
    M.state = "episode_end"
    M.t = 0
  end, true)
end

local function input()
  if M.autoplay then
    -- Tests and demos: run right, jump now and then, fire.
    local t = M.lvl.step_n
    return { right = true, jump = (t // 40) % 3 == 0, fire = (t % 20) == 0 }
  end
  local p1 = {
    left = util.held("left"), right = util.held("right"), up = util.held("up"), down = util.held("down"),
    jump = util.held("jump"), fire = util.held("fire"), change = util.pressed("change"),
    swap = util.pressed("swap"), throw = util.pressed("throw"),
  }
  if M.game.mode ~= "coop" then return p1 end
  -- Player 2: the second controller, or I J K L to move, U jump, O fire, Y change weapon.
  local function pad(b) return jazz.pad_held(b, 2) end
  local p2 = {
    left = pad("LEFT") or util.held("p2_left"), right = pad("RIGHT") or util.held("p2_right"),
    up = pad("UP") or util.held("p2_up"), down = pad("DOWN") or util.held("p2_down"),
    jump = pad("A") or util.held("p2_jump"), fire = pad("X") or pad("RT") or util.held("p2_fire"),
    change = jazz.pad_pressed("B", 2) or jazz.pad_pressed("LB", 2) or util.pressed("p2_change"),
  }
  return { p1, p2 }
end

function M.next_level()
  local lvl = M.lvl
  local nl, nw = lvl.next_level, lvl.next_world
  if lvl.next_override then nl, nw = lvl.next_override[1], lvl.next_override[2] end
  M.game.checkpoint = nil
  local function go_on()
    if nl == 99 or nw == 99 then M.episode_end(); return end
    local name = ("LEVEL%d.%03d"):format(nl, nw)
    if not jazz.data_has(name) then M.episode_end(); return end
    M.level_name = name
    M.state = "loading"
    M.t = 0
  end
  -- The level's end scene ("well done" with Jazz), unless off to a secret level.
  if lvl.scene ~= "" and nl ~= 2 and not M.autoplay then
    M.state = "scene"
    jazz.flash(0)
    cutscene.play(lvl.scene:upper(), function() scenes.pop(); go_on() end, true)
  else
    go_on()
  end
end

function M.update()
  M.t = M.t + 1
  if M.state == "loading" then
    if M.t >= 2 then M.start_level() end
    return
  end
  if M.state ~= "play" and M.state ~= "game_over" and M.state ~= "episode_end" then return end
  if M.state == "game_over" or M.state == "episode_end" then
    if M.t > 64 and (util.pressed("ok") or util.pressed("back")) or M.t > 64 * 8 then
      scenes.switch(require("scenes.mainmenu"))
    end
    return
  end
  local lvl = M.lvl
  if M.menu then
    if util.pressed("back") then M.menu = nil; return end
    if util.repeated("up") or util.repeated("down") then M.menu = 3 - M.menu end
    if util.pressed("ok") then
      util.confirm_sound()
      if M.menu == 1 then M.menu = nil else scenes.switch(require("scenes.mainmenu")) end
    end
    return
  end
  if util.pressed("menu") then M.menu = 1; return end
  if util.pressed("pause") then M.paused = not M.paused end
  if M.paused then return end
  local r = lvl:step(input())
  if r == "dead" then
    local p = lvl.party.jazz
    if p.lives < 0 then
      M.state = "game_over"
      M.t = 0
      jazz.music_stop()
    else
      -- Again from the start, or from the last checkpoint.
      M.game.checkpoint = lvl.checkpoint
      M.state = "loading"
      M.t = 0
    end
  elseif r == "done" then
    M.next_level()
  end
end

function M.draw()
  local f = A.fontmn2
  if M.state == "loading" then
    if A.menu then jazz.palette(A.menu.difficulty_palette) end
    jazz.flash(0)
    jazz.clear(0)
    util.centre(f, "LOADING " .. level_title(M.level_name), 160, 100)
    return
  end
  if M.state == "game_over" or M.state == "episode_end" then
    if A.menu then jazz.palette(A.menu.difficulty_palette) end
    jazz.flash(0)
    jazz.clear(0)
    util.centre(A.fontmn1, M.state == "game_over" and "GAME OVER" or "WELL DONE", 160, 70)
    local p = M.lvl and M.lvl.party.jazz
    if p then util.centre(f, "SCORE " .. p.score, 160, 110) end
    if M.state == "episode_end" then util.centre(f, "EPISODE COMPLETE", 160, 130) end
    return
  end
  if M.state ~= "play" then jazz.clear(0); return end
  M.lvl:draw()
  if M.paused then util.centre(A.levelfont or f, "PAUSE", 160, 80) end
  if M.menu then
    jazz.rect(80, 60, 160, 50, 31)
    local lut = A.HIGHLIGHT
    util.centre(A.levelfont or f, "CONTINUE GAME", 160, 70, M.menu == 1 and 88 or nil)
    util.centre(A.levelfont or f, "QUIT GAME", 160, 90, M.menu == 2 and 88 or nil)
    local _ = lut
  end
end

return M
