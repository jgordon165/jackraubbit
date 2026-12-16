-- Small helpers shared by the scenes and the game.
local M = {}

function M.clamp(v, lo, hi) if v < lo then return lo elseif v > hi then return hi end return v end

-- A 256-byte colour lookup string: colours first..first+amount-1 become
-- new_first + (i * new_amount) // amount; every other colour stays. (The
-- original recolours its fonts this way: a highlighted menu entry.)
function M.map_lut(first, amount, new_first, new_amount)
  local t = {}
  for i = 0, 255 do
    local v = i
    if i >= first and i < first + amount then
      v = (new_first + ((i - first) * new_amount) // amount) % 256
    end
    t[i + 1] = string.char(v)
  end
  return table.concat(t)
end

-- Keys and pad buttons by meaning. The original's keyboard: arrows, Alt to
-- jump, Space to fire, Ctrl to change weapon. The Xbox 360's pad arrives as
-- those keys (platform/xenon/sdl/SDL_xenon_video.c); a PC's pad as pad_*.
local KEYS = {
  up = { "Up", "pad_dpup", "pad_stick_up", "W" },
  down = { "Down", "pad_dpdown", "pad_stick_down", "S" },
  left = { "Left", "pad_dpleft", "pad_stick_left", "A" },
  right = { "Right", "pad_dpright", "pad_stick_right", "D" },
  jump = { "Left Alt", "Right Alt", "pad_a", "X" },
  fire = { "Space", "pad_x", "pad_trigger_right", "Z" },
  change = { "Left Ctrl", "Right Ctrl", "pad_b", "pad_leftshoulder", "C" },
  ok = { "Return", "Keypad Enter", "Space", "Left Alt", "pad_a", "pad_start" },
  back = { "Escape", "pad_b", "pad_back", "Left Ctrl" },
  pause = { "P", "Pause" },
  -- Cutscenes: the original pages on Enter and the arrows only, so mashing
  -- jump or fire at a level's end doesn't skip them. (The Xbox 360's A
  -- arrives as Alt: it pages there.)
  -- Tag team: swap who leads; Jazz throws Riff.
  swap = { "Tab", "Left Shift", "pad_y" },
  throw = { "T", "pad_rightshoulder" },
  -- Co-op player 2: a PC's second controller (pad2_...), or the keyboard.
  -- (On the Xbox 360 the second pad is read by port: scenes/play.lua.)
  p2_left = { "J", "pad2_dpleft", "pad2_stick_left" }, p2_right = { "L", "pad2_dpright", "pad2_stick_right" },
  p2_up = { "I", "pad2_dpup", "pad2_stick_up" }, p2_down = { "K", "pad2_dpdown", "pad2_stick_down" },
  p2_jump = { "U", "pad2_a" }, p2_fire = { "O", "pad2_x", "pad2_trigger_right" },
  p2_change = { "Y", "pad2_b", "pad2_leftshoulder" },
  advance = { "Return", "Keypad Enter", "Right", "Down", "pad_a", "pad_start" },
  retreat = { "Left", "Up" },
  leave = { "Escape", "pad_back" },
  menu = { "Escape", "pad_start" },
}
M.KEYS = KEYS

if jazz and jazz.platform == "xenon" then
  table.insert(KEYS.advance, "Left Alt")
  table.insert(KEYS.throw, "F1")     -- RB arrives as F1 there
end

-- The original's menu sound (SOUNDS.000's ORB10S), on choosing an entry.
function M.confirm_sound()
  local id = jazz.sound("ORB10S", 11025)
  if id then jazz.play(id, 1.0, 0) end
end

function M.held(action)
  for _, k in ipairs(KEYS[action]) do if jazz.held(k) then return true end end
  return false
end

function M.pressed(action)
  for _, k in ipairs(KEYS[action]) do if jazz.pressed(k) then return true end end
  return false
end

-- Pressed, or held long enough to repeat (menu movement).
function M.repeated(action)
  for _, k in ipairs(KEYS[action]) do
    if jazz.pressed(k) or jazz.pressed("repeat_" .. k) then return true end
  end
  return false
end

-- A number as the panel shows it, right-aligned so its last digit ends at x.
function M.number(font, n, x, y)
  local s = tostring(n)
  local w = jazz.text_size(font, s)
  jazz.text(font, s, x - w, y)
end

-- Text centred on x.
function M.centre(font, s, x, y, remap, lut)
  local w = jazz.text_size(font, s)
  return jazz.text(font, s, x - w // 2, y, remap, lut)
end

return M
