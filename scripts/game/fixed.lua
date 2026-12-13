-- The original's fixed point: 1024 units a pixel, 32 pixels a tile. Lua's
-- >> is a logical shift, so negative values go through // instead.
local M = {}

M.F1 = 1024
function M.F(n) return n * 1024 end            -- pixels to fixed
function M.I(f) return f // 1024 end           -- fixed to pixels (floor)
function M.T(t) return t * 32768 end           -- tiles to fixed
function M.FT(f) return f // 32768 end         -- fixed to tiles
M.F2, M.F4, M.F8, M.F10, M.F12, M.F16 = 2048, 4096, 8192, 10240, 12288, 16384
M.F20, M.F24, M.F32, M.F36, M.F64, M.F100 = 20480, 24576, 32768, 36864, 65536, 102400
M.F160, M.F192 = 163840, 196608
M.LW, M.LH = 256, 64

return M
