# Jazz Jackrabbit's data files

What Jackraubbit reads, as decoded in `src/formats/` and checked against the
shareware release (v1.00, July 1994). OpenJazz (GPL-2.0, AlisterT/openjazz)
was the reference for the layouts; the decoders here are Jackraubbit's own.
`jackraubbit-tool info|level|dump <data dir>` shows what each file holds, and
`dump` writes them out as BMP pictures.

Everything is little-endian.

## Common building blocks

**RLE block.** A `u16` size, then that many bytes of codes, decoded to a
length the reader knows in advance:

| Code | Meaning |
|---|---|
| `1nnnnnnn v` | `n` copies of byte `v` |
| `0nnnnnnn …` (n > 0) | the next `n` bytes as they are |
| `00000000 v` | one last byte `v`; the block ends |

The reader always moves on by the block's size, whatever the codes did.

**Palette.** 768 bytes (usually in an RLE block): 256 × RGB, 6-bit VGA levels
(0–63), widened to 8 bits as `v << 2 | v >> 4`.

**Planar pixels.** Sprites and the level font are stored as mode X planes:
byte `i` of an `n`-byte block is pixel `(i % (n/4)) * 4 + i / (n/4)`.

## BLOCKS.xxx — tileset

1. Palette (RLE), the level's palette.
2. Sky palette (RLE): copied into colours 156–255 as the view moves (sky levels).
3. A second sky palette (RLE), skipped.
4. Up to four sets, each a 2-byte marker: `ok` = 60 tiles follow, each an RLE
   block of 32 × 32 pixels; two spaces = an empty set.

Colour 127 is transparent in tiles.

## LEVELn.xxx — level

`DD` `1A` at the start. From offset 39 a series of RLE blocks and fields:

| Block / field | Contents |
|---|---|
| map | 256 × 64 cells, column by column, 2 bytes each: tile; bit 7 "black background", bits 0–6 the event (0–127) |
| (block) | a second layer, unused |
| masks | 256 tiles × 8 bytes: each byte a row of eight 4 × 4-pixel cells, bit `x` = solid |
| paths | 16 × 512 bytes: `u16` length, then (y, x) signed byte pairs (x × 4 pixels) |
| events | 127 × 32 bytes (below) |
| (block) | the events' names |
| animations | 128 × 64 bytes: shoot x, shoot y, accessory, accessory x, accessory y, y offset, frame count; then 19 sprite numbers, 19 x offsets (× 4 px), 19 y offsets |
| (block) | the animations' names |
| 16 × 9 + 9 bytes | block names and unknowns |
| 32 × `u16` | sound rates (Hz) |
| 32 × 9 bytes | sound names (length byte + 8), looked up in SOUNDS.000 |
| 13 bytes | music file (length byte + 12), e.g. `song0.psm` |
| 13 bytes | skipped |
| 13 bytes | end-of-level scene (length byte + 12) |
| 39 bytes | skipped |
| `u16`, `u16` | start x, start y − 1 (tiles) |
| `u8`, `u8` | next level, next world (99 = the episode ends) |
| `u16` | jump height |
| 2 bytes | skipped |
| `u16` | water level (pixels − 17) |
| `u8` | animation speed |
| 2 bytes | skipped |
| (block) | 38 player animations (`u16` each; the first byte is the animation) |
| 4 bytes | misc animations: sparkle, Devan's head, explosion 1, explosion 2 |
| (block) | 32 bullet types × 20 bytes: sprites (4 directions), x speeds, y speeds, gravity, finish anim, finish sound, behaviour, start sound |
| (block) | the bullets' names |
| `u8` | palette effect: 2 sky, 8 parallax (8 × 8 colours at 128), 9 diagonal (32 at 128), 11 water |
| `u8`, `u8` | sky orb flag, sky orb tile |
| 11 bytes | level sounds (jump, hurt, …, as sound numbers) |
| 11 bytes | level animations |

The header skip at the start (eight blocks, 598 bytes, a block, 4 bytes, two
blocks, 25 bytes, a block, 3 bytes) reaches the level number (`xor 210`),
world (`xor 4`), the enemy counts for easy / hard / turbo, the item count and
the tileset extension (`999` = the world's own).

### Events (32 bytes each)

| Byte | Field |
|---|---|
| 0 | difficulty (shown on this one and harder) |
| 2 | reflection |
| 4 | movement (signed): how it moves (walks, follows a path, swings, …) |
| 5, 6 | left / right animation (bit 7: explodes into pieces) |
| 8 | magnitude (signed) |
| 9 | strength: hits to destroy (0 = can't be shot) |
| 10 | modifier: what it is (0 enemy, 2 health, 4 extra life, 6 platform, 10 checkpoint, 12 rapid fire, 15–20 ammo, 26 fast feet, 27 level end, 29 spring, 37 gem, …) |
| 11 | points (× 10) |
| 12, 13 | bullet type, bullet period |
| 15 | speed − 1 |
| 17 | animation speed − 1 |
| 21 | sound |
| 22, 23 | multi A, multi B (signed; meaning depends on the event) |
| 24, 25, 26 | piece size, pieces, angle |
| 28–31 | left / right finish animation, left / right shooting animation |

Events 122 (one-way floor), 123 (animated foreground tile), 124, 125
(foreground tiles) and 126 (spikes) are cell flags, not things.

## SPRITES.xxx and MAINCHAR.000

`SPRITES.<world>` starts with a `u16` count `n`, then `n` x offsets (× 4 px)
and `n` y offsets. Both files then hold sprite records in the same order
(MAINCHAR.000 after 2 bytes); a record starting `FF` is a 2-byte placeholder.
Sprite `i` is the world's record if it has one, else MAINCHAR.000's.

A record: `u16` width / 4, `u16` height, 2 bytes, `u16` mask offset, `u16`
pixel bytes / 4. With no mask, `width × height` planar pixels follow. With a
mask, the height grows by one, the mask (one bit per pixel, four to a byte in
the low bits) sits `mask offset` bytes on, and then one byte for each set bit,
in plane order. Colour 254 is transparent.

## PANEL.000

One RLE block of 46 272 bytes, 320 wide: the 32-pixel status bar at the top,
the big panel font at row 40 (40 glyphs, 8 × 8: space, digits, A–Z, `-:.`),
the small one at row 48 (13 glyphs, 8 × 7: space, digits, ∞ in two halves),
and six 64 × 26 ammo pictures from row 55 (in a 4-column interleave).

## MENU.000

Palette, the main menu picture and its highlighted copy (RLE, 320 × 200, colour
0 transparent); the Holiday Hare release has three more blocks (its Christmas
set) here; then the difficulty palette (also the menus' palette) and picture
(four 160 × 100 quarters, one per difficulty); then the episode palette and
the episode pictures (134 × 110 each) until the end of the file.

## SOUNDS.000

`sfx` `1A`; the last 4 bytes are the offset of a table of 18-byte entries to
the end of the file: name (12 bytes), `u32` offset, `u16` length. Samples are
signed 8-bit mono; the rate comes from the level that plays them.

## Fonts

`*.0FN`: `Digital Dimensions` `1A`, space width, line height, then glyphs:
`u16` size, and if size > 4 an RLE block of that size holding `u16` width,
`u16` height and the pixels. Glyph order: (blank), a–z, A–Z, 0–9, then
punctuation. FONTMN1 has only the a–z slots; Jackraubbit lets either case
use the other.

`FONTS.000` (the level font): `u16` count, then per glyph `u16` width / 4,
`u16` height, 4 bytes, planar pixels.

## PLANET.xxx

`u16` id (the planet; worlds on the same planet share it, so "now
approaching" shows only on arriving), the name (length byte + text), a raw
768-byte palette, then the planet: 64 × 55 pixels, colour 0 transparent.

## *.0SC — cutscenes

`Digital Dimensions` `1A`, `u32` offset of the data table, `u16` page count,
then a `u32` offset per page. At the data offset: `u16` items − 1, then a
`u32` offset per item. Each data item starts with a `u16`:

- `AN`: an animation. `u16`, `u16`, then tagged parts: `SL` (a `u16`, a count
  and that many length-prefixed sound names, played at 11 025 Hz) and `PL`:
  `u16`, a raw palette, then blocks of `u16` tag + `u16` size: `11` the
  first picture (RLE codes, no size in front), `1L` a first picture in the
  column format below, `FF` and `][` frames, `RR` loop it, `ST` the last
  frame's sound (`u8` number, 2 bytes), `00` padding (zero longs), `_E` the
  end. `RN`, `RB`, `RL`, `MX` and `RC` are other frame kinds, not decoded.
- anything else is that item's length: a type byte 3–7 makes it a picture
  (`u16` width, then `u8` height for 3 or `u16` for 4–7; 3–4 are RLE codes
  with no size, 5–7 RLE codes over the width and height too); other types
  are a palette whose RLE block starts at the length itself.

Frames only change what moves: `][` frames are runs of columns (`7F` `u16`
`c`: that many columns filled with `c` to the bottom; `FF` `u16`: skip;
`80`+n: skip n + 1; `40`+n `c`: fill n + 1 columns; else n + 1 raw column
colours, `FF` meaning unchanged). `FF` frames alternate skipped and drawn
runs along the rows (copy, copy from the row above, fill).

A page is a script: `50`, `u16` id, `u16` palette (a data item), then
commands until the next `50`: `L` background (x, y, picture), `A6` animation
(`u32` loops, `u16` speed: frames a second × 256, `u16` item), `A7` go on
when it ends, `]` seconds to show (0 = until a key), `*` music, `-` / `Q`
stop it, `X` define a font (id, name), `F` font, `G` position, `W` text box,
`J` alignment, `A` colour (added to the glyphs'), `DB` shadow, `_` line
spacing, `^` / `@` a line of text (glyph numbers; `8A`, `8B` the page count
and number), `B1` fade time, `?` transition, `#` a yes / no page.

## Music: *.PSM

Epic MegaGames MASI modules, played with libxmp.

## Still to come

- `BONUSMAP.xxx` / `BONUS.000` (the 3D bonus stages), `MACRO.n` (the demos).
- The guardians (movements 41 and 60) and thrown bullets (behaviour 4).
