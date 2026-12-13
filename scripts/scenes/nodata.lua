-- Shown when the game's files are missing. There are no game fonts without
-- the data, so the explanation is drawn in the built-in 5x8 font (and goes to
-- a native dialog where there is one, and stderr). On the Xbox 360 the
-- screen is the only place it can be read.
local M = {}

function M.enter()
  local msg = "Jackraubbit needs the files from your own copy of Jazz Jackrabbit "
    .. "(the shareware episode or the full game): JAZZ.EXE's folder, with MENU.000, BLOCKS.000, LEVEL0.000 and the rest.\n\n"
    .. (jazz.platform == "xenon" and "Copy them into the data folder inside the jackraubbit folder on your USB stick.\n\n"
        or "Copy them next to jackraubbit, or start it with --data <folder>.\n\n")
    .. jazz.data_error()
  io.stderr:write(msg, "\n")
  if not jazz.headless() then jazz.message("Jackraubbit: game data not found", msg) end
  for i = 0, 255 do jazz.palette_rgb(i, i // 3, i, i // 3) end
  M.t = 0
  M.lines = {}
  for para in (msg .. "\n"):gmatch("(.-)\n") do
    local line = ""
    for word in para:gmatch("%S+") do
      if #line + #word + 1 > 50 and line ~= "" then M.lines[#M.lines + 1] = line; line = word
      else line = line == "" and word or line .. " " .. word end
    end
    M.lines[#M.lines + 1] = line
  end
end

function M.update()
  M.t = M.t + 1
  if jazz.pressed("Escape") or jazz.pressed("Return") then jazz.quit() end
end

function M.draw()
  jazz.clear(0)
  local y = (M.t // 2) % (jazz.H + 20) - 10
  jazz.rect(0, y, jazz.W, 2, 60)
  for i, line in ipairs(M.lines) do jazz.sys_text(line, 10, 10 + (i - 1) * 10, 255) end
end

return M
