-- Riff's frames in riff.raw (drawn by tools/make_riff.py; don't edit by hand).
-- x, y, w, h in the sheet; ax, ay: the anchor (between his feet) within the frame.
return {
  width = 1041, height = 31,
  anims = {
    stand = { { x = 0, y = 0, w = 26, h = 31, ax = 14, ay = 31 }, { x = 26, y = 0, w = 27, h = 31, ax = 15, ay = 31 }, { x = 53, y = 0, w = 27, h = 31, ax = 15, ay = 31 }, { x = 80, y = 0, w = 27, h = 31, ax = 15, ay = 31 } },
    walk = { { x = 107, y = 0, w = 28, h = 31, ax = 15, ay = 31 }, { x = 135, y = 0, w = 29, h = 31, ax = 16, ay = 30 }, { x = 164, y = 0, w = 29, h = 31, ax = 16, ay = 30 }, { x = 193, y = 0, w = 28, h = 31, ax = 15, ay = 31 }, { x = 221, y = 0, w = 27, h = 31, ax = 14, ay = 30 }, { x = 248, y = 0, w = 27, h = 31, ax = 14, ay = 30 } },
    run = { { x = 275, y = 0, w = 32, h = 30, ax = 17, ay = 30 }, { x = 307, y = 0, w = 33, h = 29, ax = 18, ay = 28 }, { x = 340, y = 0, w = 32, h = 30, ax = 17, ay = 30 }, { x = 372, y = 0, w = 31, h = 29, ax = 16, ay = 28 } },
    jump = { { x = 403, y = 0, w = 28, h = 30, ax = 18, ay = 30 } },
    fall = { { x = 431, y = 0, w = 21, h = 30, ax = 12, ay = 30 } },
    glide = { { x = 452, y = 0, w = 33, h = 29, ax = 20, ay = 30 }, { x = 485, y = 0, w = 31, h = 28, ax = 20, ay = 29 } },
    shoot = { { x = 516, y = 0, w = 25, h = 31, ax = 14, ay = 31 }, { x = 541, y = 0, w = 23, h = 31, ax = 13, ay = 31 } },
    hurt = { { x = 564, y = 0, w = 20, h = 30, ax = 14, ay = 30 } },
    die = { { x = 584, y = 0, w = 25, h = 30, ax = 16, ay = 30 }, { x = 609, y = 0, w = 29, h = 21, ax = 17, ay = 24 }, { x = 638, y = 0, w = 31, h = 22, ax = 19, ay = 20 }, { x = 669, y = 0, w = 23, h = 26, ax = 14, ay = 24 } },
    lookup = { { x = 692, y = 0, w = 23, h = 31, ax = 16, ay = 31 } },
    crouch = { { x = 715, y = 0, w = 24, h = 30, ax = 12, ay = 28 } },
    swim = { { x = 739, y = 0, w = 30, h = 29, ax = 17, ay = 29 }, { x = 769, y = 0, w = 30, h = 29, ax = 17, ay = 29 }, { x = 799, y = 0, w = 30, h = 28, ax = 17, ay = 29 }, { x = 829, y = 0, w = 30, h = 29, ax = 17, ay = 29 } },
    spring = { { x = 859, y = 0, w = 21, h = 30, ax = 13, ay = 28 } },
    thrown = { { x = 880, y = 0, w = 28, h = 29, ax = 19, ay = 31 }, { x = 908, y = 0, w = 29, h = 28, ax = 10, ay = 31 }, { x = 937, y = 0, w = 28, h = 24, ax = 9, ay = 22 }, { x = 965, y = 0, w = 29, h = 23, ax = 19, ay = 21 } },
    cheer = { { x = 994, y = 0, w = 23, h = 31, ax = 15, ay = 31 }, { x = 1017, y = 0, w = 24, h = 31, ax = 16, ay = 29 } },
  },
}
