-- Riff's frames in riff.raw (drawn by tools/make_riff.py; don't edit by hand).
-- x, y, w, h in the sheet; ax, ay: the anchor (between his feet) within the frame.
return {
  width = 1055, height = 34,
  anims = {
    stand = { { x = 0, y = 0, w = 26, h = 33, ax = 14, ay = 33 }, { x = 26, y = 0, w = 27, h = 34, ax = 15, ay = 34 }, { x = 53, y = 0, w = 27, h = 33, ax = 15, ay = 33 }, { x = 80, y = 0, w = 27, h = 34, ax = 15, ay = 34 } },
    walk = { { x = 107, y = 0, w = 28, h = 33, ax = 15, ay = 33 }, { x = 135, y = 0, w = 29, h = 33, ax = 16, ay = 33 }, { x = 164, y = 0, w = 29, h = 33, ax = 16, ay = 33 }, { x = 193, y = 0, w = 28, h = 33, ax = 15, ay = 33 }, { x = 221, y = 0, w = 27, h = 33, ax = 14, ay = 33 }, { x = 248, y = 0, w = 27, h = 33, ax = 14, ay = 33 } },
    run = { { x = 275, y = 0, w = 32, h = 32, ax = 17, ay = 32 }, { x = 307, y = 0, w = 33, h = 30, ax = 18, ay = 31 }, { x = 340, y = 0, w = 32, h = 32, ax = 17, ay = 32 }, { x = 372, y = 0, w = 31, h = 30, ax = 16, ay = 31 } },
    jump = { { x = 403, y = 0, w = 28, h = 32, ax = 18, ay = 33 } },
    fall = { { x = 431, y = 0, w = 21, h = 33, ax = 12, ay = 33 } },
    glide = { { x = 452, y = 0, w = 33, h = 30, ax = 20, ay = 33 }, { x = 485, y = 0, w = 31, h = 30, ax = 20, ay = 32 } },
    shoot = { { x = 516, y = 0, w = 25, h = 33, ax = 14, ay = 33 }, { x = 541, y = 0, w = 23, h = 34, ax = 13, ay = 34 } },
    hurt = { { x = 564, y = 0, w = 20, h = 33, ax = 14, ay = 33 } },
    die = { { x = 584, y = 0, w = 28, h = 33, ax = 17, ay = 33 }, { x = 612, y = 0, w = 31, h = 22, ax = 19, ay = 25 }, { x = 643, y = 0, w = 32, h = 24, ax = 20, ay = 22 }, { x = 675, y = 0, w = 26, h = 27, ax = 15, ay = 25 } },
    lookup = { { x = 701, y = 0, w = 23, h = 33, ax = 16, ay = 33 } },
    crouch = { { x = 724, y = 0, w = 24, h = 30, ax = 12, ay = 28 } },
    swim = { { x = 748, y = 0, w = 31, h = 31, ax = 17, ay = 32 }, { x = 779, y = 0, w = 31, h = 32, ax = 17, ay = 32 }, { x = 810, y = 0, w = 31, h = 31, ax = 17, ay = 32 }, { x = 841, y = 0, w = 31, h = 32, ax = 17, ay = 32 } },
    spring = { { x = 872, y = 0, w = 22, h = 33, ax = 13, ay = 31 } },
    thrown = { { x = 894, y = 0, w = 28, h = 29, ax = 19, ay = 33 }, { x = 922, y = 0, w = 28, h = 28, ax = 8, ay = 31 }, { x = 950, y = 0, w = 28, h = 22, ax = 9, ay = 20 }, { x = 978, y = 0, w = 28, h = 23, ax = 20, ay = 21 } },
    cheer = { { x = 1006, y = 0, w = 24, h = 33, ax = 15, ay = 33 }, { x = 1030, y = 0, w = 25, h = 34, ax = 16, ay = 32 } },
  },
}
