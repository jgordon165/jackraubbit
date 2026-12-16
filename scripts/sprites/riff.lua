-- Riff's frames in riff.raw (drawn by tools/make_riff.py; don't edit by hand).
-- x, y, w, h in the sheet; ax, ay: the anchor (between his feet) within the frame.
return {
  width = 1040, height = 30,
  anims = {
    stand = { { x = 0, y = 0, w = 26, h = 30, ax = 14, ay = 30 }, { x = 26, y = 0, w = 27, h = 30, ax = 15, ay = 30 }, { x = 53, y = 0, w = 27, h = 30, ax = 15, ay = 30 }, { x = 80, y = 0, w = 27, h = 30, ax = 15, ay = 30 } },
    walk = { { x = 107, y = 0, w = 28, h = 30, ax = 15, ay = 30 }, { x = 135, y = 0, w = 29, h = 30, ax = 16, ay = 29 }, { x = 164, y = 0, w = 29, h = 30, ax = 16, ay = 29 }, { x = 193, y = 0, w = 28, h = 30, ax = 15, ay = 30 }, { x = 221, y = 0, w = 27, h = 30, ax = 14, ay = 29 }, { x = 248, y = 0, w = 27, h = 30, ax = 14, ay = 29 } },
    run = { { x = 275, y = 0, w = 32, h = 29, ax = 17, ay = 29 }, { x = 307, y = 0, w = 33, h = 28, ax = 18, ay = 27 }, { x = 340, y = 0, w = 32, h = 29, ax = 17, ay = 29 }, { x = 372, y = 0, w = 31, h = 28, ax = 16, ay = 27 } },
    jump = { { x = 403, y = 0, w = 28, h = 29, ax = 18, ay = 29 } },
    fall = { { x = 431, y = 0, w = 21, h = 30, ax = 12, ay = 30 } },
    glide = { { x = 452, y = 0, w = 33, h = 28, ax = 20, ay = 29 }, { x = 485, y = 0, w = 31, h = 28, ax = 20, ay = 29 } },
    shoot = { { x = 516, y = 0, w = 25, h = 30, ax = 14, ay = 30 }, { x = 541, y = 0, w = 24, h = 30, ax = 13, ay = 30 } },
    hurt = { { x = 565, y = 0, w = 20, h = 29, ax = 14, ay = 29 } },
    die = { { x = 585, y = 0, w = 24, h = 29, ax = 15, ay = 29 }, { x = 609, y = 0, w = 28, h = 21, ax = 16, ay = 24 }, { x = 637, y = 0, w = 30, h = 22, ax = 18, ay = 20 }, { x = 667, y = 0, w = 23, h = 26, ax = 14, ay = 24 } },
    lookup = { { x = 690, y = 0, w = 23, h = 30, ax = 16, ay = 30 } },
    crouch = { { x = 713, y = 0, w = 24, h = 29, ax = 12, ay = 27 } },
    swim = { { x = 737, y = 0, w = 30, h = 28, ax = 17, ay = 28 }, { x = 767, y = 0, w = 30, h = 28, ax = 17, ay = 28 }, { x = 797, y = 0, w = 30, h = 27, ax = 17, ay = 28 }, { x = 827, y = 0, w = 30, h = 28, ax = 17, ay = 28 } },
    spring = { { x = 857, y = 0, w = 22, h = 29, ax = 13, ay = 27 } },
    thrown = { { x = 879, y = 0, w = 28, h = 28, ax = 19, ay = 30 }, { x = 907, y = 0, w = 28, h = 28, ax = 10, ay = 31 }, { x = 935, y = 0, w = 28, h = 24, ax = 9, ay = 22 }, { x = 963, y = 0, w = 28, h = 23, ax = 18, ay = 21 } },
    cheer = { { x = 991, y = 0, w = 24, h = 30, ax = 15, ay = 30 }, { x = 1015, y = 0, w = 25, h = 30, ax = 16, ay = 28 } },
  },
}
