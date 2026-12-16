-- Riff's frames in riff.raw (drawn by tools/make_riff.py; don't edit by hand).
-- x, y, w, h in the sheet; ax, ay: the anchor (between his feet) within the frame.
return {
  width = 1087, height = 32,
  anims = {
    stand = { { x = 0, y = 0, w = 27, h = 31, ax = 15, ay = 31 }, { x = 27, y = 0, w = 28, h = 32, ax = 16, ay = 32 }, { x = 55, y = 0, w = 28, h = 31, ax = 16, ay = 31 }, { x = 83, y = 0, w = 28, h = 32, ax = 16, ay = 32 } },
    walk = { { x = 111, y = 0, w = 29, h = 32, ax = 16, ay = 32 }, { x = 140, y = 0, w = 29, h = 32, ax = 16, ay = 31 }, { x = 169, y = 0, w = 29, h = 32, ax = 16, ay = 31 }, { x = 198, y = 0, w = 29, h = 32, ax = 16, ay = 32 }, { x = 227, y = 0, w = 28, h = 32, ax = 15, ay = 31 }, { x = 255, y = 0, w = 28, h = 32, ax = 15, ay = 31 } },
    run = { { x = 283, y = 0, w = 33, h = 31, ax = 18, ay = 31 }, { x = 316, y = 0, w = 34, h = 30, ax = 19, ay = 29 }, { x = 350, y = 0, w = 33, h = 31, ax = 18, ay = 31 }, { x = 383, y = 0, w = 32, h = 30, ax = 17, ay = 29 } },
    jump = { { x = 415, y = 0, w = 29, h = 31, ax = 19, ay = 31 } },
    fall = { { x = 444, y = 0, w = 22, h = 31, ax = 12, ay = 31 } },
    glide = { { x = 466, y = 0, w = 33, h = 29, ax = 20, ay = 30 }, { x = 499, y = 0, w = 32, h = 29, ax = 20, ay = 30 } },
    shoot = { { x = 531, y = 0, w = 26, h = 31, ax = 15, ay = 31 }, { x = 557, y = 0, w = 24, h = 32, ax = 14, ay = 32 } },
    hurt = { { x = 581, y = 0, w = 21, h = 31, ax = 14, ay = 31 } },
    die = { { x = 602, y = 0, w = 25, h = 31, ax = 16, ay = 31 }, { x = 627, y = 0, w = 29, h = 22, ax = 17, ay = 25 }, { x = 656, y = 0, w = 31, h = 22, ax = 19, ay = 20 }, { x = 687, y = 0, w = 24, h = 27, ax = 15, ay = 25 } },
    lookup = { { x = 711, y = 0, w = 25, h = 31, ax = 17, ay = 31 } },
    crouch = { { x = 736, y = 0, w = 25, h = 31, ax = 13, ay = 29 } },
    swim = { { x = 761, y = 0, w = 33, h = 30, ax = 18, ay = 30 }, { x = 794, y = 0, w = 33, h = 30, ax = 18, ay = 30 }, { x = 827, y = 0, w = 33, h = 29, ax = 18, ay = 30 }, { x = 860, y = 0, w = 33, h = 30, ax = 18, ay = 30 } },
    spring = { { x = 893, y = 0, w = 24, h = 31, ax = 14, ay = 29 } },
    thrown = { { x = 917, y = 0, w = 30, h = 29, ax = 20, ay = 31 }, { x = 947, y = 0, w = 29, h = 30, ax = 10, ay = 32 }, { x = 976, y = 0, w = 29, h = 24, ax = 10, ay = 22 }, { x = 1005, y = 0, w = 29, h = 24, ax = 19, ay = 22 } },
    cheer = { { x = 1034, y = 0, w = 26, h = 31, ax = 16, ay = 31 }, { x = 1060, y = 0, w = 27, h = 32, ax = 17, ay = 30 } },
  },
}
