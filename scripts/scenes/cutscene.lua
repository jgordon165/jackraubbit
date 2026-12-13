-- A .0SC cutscene: the startup intro, instructions, order info, the end of
-- a level or an episode. Pages show pictures or an animation, with texts;
-- a page moves on after its time, when its animation ends (if it says so)
-- or with a key (right / down / Enter forward, left / up back, Esc out).
-- arg: { file = "STARTUP.0SC", after = function() ... end [, music_after = true] }
local scenes = require("core.scenes")
local util = require("core.util")
local A = require("game.assets")

local M = {}

local FONTS = { FONT2 = "font2", FONTBIG = "fontbig", FONTINY = "fontiny", FONTMN1 = "fontmn1", FONTMN2 = "fontmn2" }

-- Plays `file` if the data has it; otherwise goes straight to `after`.
function M.play(file, after, push)
  local sc = jazz.data_has(file) and jazz.load_scene(file)
  if not sc then
    if after then after() end
    return false
  end
  local arg = { scene = sc, after = after }
  if push then scenes.push(M, arg) else scenes.switch(M, arg) end
  return true
end

local function done()
  local after = M.after
  jazz.fade(1)
  if after then after() else scenes.pop() end
end

function M.enter(arg)
  A.load()
  M.sc = arg.scene
  M.after = arg.after
  M.index = 1
  M.ms = 0
  M:new_page()
end

function M:new_page()
  local pg = M.sc.pages[M.index]
  M.page_ms = M.ms
  M.frame = nil          -- the animation starts over
  M.next_frame_at = 0
  M.continue = false
  local pal = M.sc.palettes[pg.palette]
  if pal then jazz.palette(pal) end
  M.fade_ms = pg.fade > 0 and pal and pg.fade or 0
  if pg.music ~= "" then jazz.music(pg.music) end
end

function M.turn(d)
  local pg = M.sc.pages[M.index]
  if pg.stop_music then jazz.music_stop() end
  M.index = M.index + d
  if M.index > #M.sc.pages then done(); return end
  if M.index < 1 then M.index = 1 end
  M:new_page()
end

-- Keys do nothing for the first moments of a page, so a key still held or
-- mashed from the level doesn't skip it.
local LOCKOUT_MS = 600

function M.update()
  M.ms = M.ms + 1000 / 64
  local pg = M.sc.pages[M.index]
  if M.ms - M.page_ms < LOCKOUT_MS then
    M.step_anim(pg)
    return
  end
  if util.pressed("leave") or (pg.yes_no and jazz.pressed("N")) or jazz.pressed("mouse_right") then
    if pg.stop_music then jazz.music_stop() end
    done()
    return
  end
  local fwd, back
  if pg.yes_no then
    fwd = util.pressed("advance") or jazz.pressed("Y")
  else
    back = util.pressed("retreat")
    fwd = util.pressed("advance") or jazz.pressed("mouse_left")
  end
  if (back and M.index > 1) then M.turn(-1); return end
  local elapsed = M.ms - M.page_ms
  if fwd or M.continue or (pg.time ~= 0 and pg.time ~= 256 and elapsed >= pg.time * 1000) then
    M.turn(1)
    return
  end
  M.step_anim(pg)
end

-- The animation, frame by frame at its own speed.
function M.step_anim(pg)
  local a = pg.anim >= 0 and M.sc.anims[pg.anim]
  if a and #M.sc.pages[M.index].backgrounds == 0 and M.ms >= M.next_frame_at then
    local per = (pg.anim_speed >> 8) > 0 and 1000 / (pg.anim_speed >> 8) or 100
    M.next_frame_at = M.ms + per
    if M.frame == nil then
      jazz.scene_anim(M.sc.id, pg.anim, 0)
      M.frame = 0
    else
      M.frame = M.frame + 1
      local _, snd = jazz.scene_anim(M.sc.id, pg.anim, M.frame)
      if snd and snd > 0 and a.sounds[snd] then jazz.play(jazz.sound(a.sounds[snd], 11025), 1, 0) end
      if M.frame >= a.frames then
        M.frame = nil
        if not a.reverse and pg.time == 0 and not pg.yes_no and pg.next_after_anim ~= 0 then M.continue = true end
      end
    end
  end
end

function M.draw()
  local pg = M.sc.pages[M.index]
  local elapsed = M.ms - M.page_ms
  jazz.fade(M.fade_ms > 0 and math.min(1, elapsed / M.fade_ms) or 1)
  if #pg.backgrounds > 0 then
    jazz.clear(0)
    for _, b in ipairs(pg.backgrounds) do
      local id = M.sc.images[b.image]
      if id then jazz.image(id, b.x, b.y) end
    end
  elseif pg.anim >= 0 and M.sc.anims[pg.anim] then
    jazz.scene_anim(M.sc.id, pg.anim, -1)
  else
    jazz.clear(0)
  end
  -- Texts: each continues where the last left off, a line lower.
  local x, y, extra = 0, 0, 0
  local rx, ry, rw = 0, 0, 320
  for _, t in ipairs(pg.texts) do
    local fname = M.sc.fonts[t.font]
    local font = fname and A[FONTS[fname] or "font2"]
    if font then
      if t.x ~= -1 then x, y = t.x, t.y end
      if t.rect_x ~= -1 then rx, ry, rw = t.rect_x, t.rect_y, t.rect_w; x, y = 0, 0 end
      if t.extra_line ~= -1 then extra = t.extra_line end
      local w, h = jazz.text_raw_width(font, t.text)
      if #t.text > 0 then
        local tx, ty = rx + x, ry + y
        if t.align == 1 then tx = tx + rw - w elseif t.align == 2 then tx = tx + (rw - w) // 2 end
        if t.shadow ~= -1 then jazz.text_raw(font, t.text, tx - 1, ty + 2, 0, 0) end
        jazz.text_raw(font, t.text, tx, ty, t.colour)
      end
      y = y + extra + h
    end
  end
end

return M
