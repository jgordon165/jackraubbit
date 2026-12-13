// Jazz Jackrabbit (Epic MegaGames, 1994) data files. No SDL and no Lua here,
// so the tools and tests use them on their own. docs/formats.md has the
// layouts; the file names are the original's:
//
//   BLOCKS.<w>    tileset: palette, sky palette, up to 240 32x32 tiles
//   LEVEL<l>.<w>  level: 256x64 map, tile masks, events, animations, ...
//   SPRITES.<w>   the world's sprites (over MAINCHAR.000's, by index)
//   PLANET.<w>    the world's name (and its planet picture)
//   PANEL.000     the status bar, ammo pictures and the panel fonts
//   MENU.000      main menu, difficulty and episode pictures
//   SOUNDS.000    every sound effect (8-bit PCM), by name
//   *.0FN         the "Digital Dimensions" fonts; FONTS.000 the level font
//   *.PSM         music (Epic MegaGames MASI modules; played by libxmp)
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "formats/reader.h"

namespace jackraubbit {

// A paletted image. key >= 0: pixels of that index are transparent.
struct Image {
    int width = 0, height = 0;
    int x_offset = 0, y_offset = 0;   // sprites: where to draw, from the anchor
    int key = -1;
    Bytes pixels;                     // width * height palette indices
    bool empty() const { return width <= 0 || height <= 0; }
};

// ---- Tileset (BLOCKS.xxx) ----------------------------------------------------
constexpr int kTile = 32;           // tiles are 32x32
constexpr int kTileKey = 127;       // transparent index in tiles
struct Tileset {
    Palette palette{};
    Palette sky{};                  // the sky's colours (indices 156.. on sky levels)
    int count = 0;
    Bytes pixels;                   // count * 32 * 32, tile after tile
};
bool decode_tileset(const Bytes& data, Tileset& out);

// ---- Level (LEVELn.xxx) --------------------------------------------------------
constexpr int kLevelW = 256, kLevelH = 64;
constexpr int kEvents = 127, kEventLen = 32;
constexpr int kAnims = 128;
constexpr int kPaths = 16;
constexpr int kPlayerAnims = 38;
constexpr int kBullets = 32, kBulletLen = 20;
constexpr int kLevelSounds = 11, kLevelAnimRefs = 11;
constexpr int kSoundSlots = 32;

struct Cell { uint8_t tile = 0, bg = 0, event = 0; };

struct EventDef {
    // The raw 32 bytes, and the fields the game is known to read.
    std::array<uint8_t, kEventLen> raw{};
    int difficulty = 0, reflection = 0, movement = 0;
    int anim_left = 0, anim_right = 0, anim_lfinish = 0, anim_rfinish = 0, anim_lshoot = 0, anim_rshoot = 0;
    int magnitude = 0, strength = 0, modifier = 0, points = 0, bullet = 0, bullet_period = 0;
    int speed = 1, anim_speed = 1, sound = 0, multi_a = 0, multi_b = 0, piece_size = 0, pieces = 0, angle = 0;
};

struct AnimFrame { int sprite = 0, dx = 0, dy = 0; };   // dx is in 4-pixel units
struct AnimDef {
    int shoot_x = 0, shoot_y = 0, accessory = 0, acc_x = 0, acc_y = 0, y_offset = 0;
    std::vector<AnimFrame> frames;
};

struct PathDef { std::vector<int> x, y; };   // x already in pixels (<< 2)

struct SoundRef { int rate = 0; std::string name; };

struct Level {
    int level_num = 0, world_num = 0;        // this level (xor-decoded)
    int enemies_easy = 0, enemies_hard = 0, enemies_turbo = 0, items = 0;
    std::string blocks_ext;                  // "999" = BLOCKS.<world>
    std::array<Cell, kLevelW * kLevelH> grid{};   // [y * 256 + x]
    std::vector<std::array<uint8_t, 64>> masks;   // 256 tiles: 8x8 cells of 4x4 pixels, 1 = solid
    std::array<PathDef, kPaths> paths{};
    std::array<EventDef, kEvents> events{};
    std::array<AnimDef, kAnims> anims{};
    std::array<SoundRef, kSoundSlots> sounds{};
    std::string music;                       // e.g. "SONG0.PSM"
    std::string scene;                       // the end-of-level scene, e.g. "END.0SC"
    int start_x = 0, start_y = 0;            // in tiles
    int next_level = 0, next_world = 0;
    int jump_height = -5;
    int water_level = 0;                     // pixels (as the original: value + 17 tiles' worth, see .cpp)
    int anim_speed = 119;
    std::array<int, kPlayerAnims> player_anims{};
    std::array<int, 4> misc_anims{};         // sparkle, dev head, explosion 1, explosion 2
    std::vector<std::array<uint8_t, kBulletLen>> bullets;
    int palette_effect = 0;                  // 2 sky, 8 parallax, 9 diagonal, 11 water
    int sky_orb = 0;
    std::array<int, kLevelSounds> level_sounds{};
    std::array<int, kLevelAnimRefs> level_anims{};
};
bool decode_level(const Bytes& data, Level& out, std::string* err = nullptr);

// ---- Sprites (SPRITES.xxx over MAINCHAR.000) -------------------------------------
constexpr int kSpriteKey = 254;
// The world's sprite set: entry i is SPRITES.<w>'s sprite i if it has one,
// else MAINCHAR.000's. Offsets come from SPRITES.<w>.
bool decode_sprites(const Bytes& world, const Bytes& mainchar, std::vector<Image>& out);

// ---- PLANET.xxx ------------------------------------------------------------------
std::string decode_planet_name(const Bytes& data);

// ---- Fonts -------------------------------------------------------------------------
struct Font {
    std::vector<Image> glyphs;
    std::array<int, 128> map{};      // ASCII -> glyph, -1 none
    int space = 5, line = 8;
    int key = 0;                     // transparent index
    Font() { map.fill(-1); }
};
// FONT2/FONTBIG/FONTINY/FONTMN1/FONTMN2.0FN ("Digital Dimensions" header).
bool decode_font_0fn(const Bytes& data, Font& out);
// FONTS.000, the in-level font.
bool decode_font_level(const Bytes& data, Font& out);
// The panel's two fonts, cut out of PANEL.000's picture (big: 40 glyphs, 8x8).
bool panel_font(const Bytes& panel_pixels, bool big, Font& out);

// ---- PANEL.000 ----------------------------------------------------------------------
constexpr int kPanelBytes = 46272;   // 320 x 144.6: the panel picture and the strips below it
struct Panel {
    Bytes raw;                       // the whole 46272 bytes, 320 wide
    Image bar;                       // the status bar, 320x32
    std::array<Image, 6> ammo;       // the ammo pictures, 64x26
};
bool decode_panel(const Bytes& data, Panel& out);

// ---- MENU.000 -----------------------------------------------------------------------
struct Menu {
    Palette palette{};               // main menu
    Image background, highlight;     // 320x200
    Palette difficulty_palette{};    // also the menus' palette
    Image difficulty;                // 320x200
    Palette episode_palette{};
    std::vector<Image> episodes;     // 134x110
};
bool decode_menu(const Bytes& data, Menu& out);

// ---- SOUNDS.000 ---------------------------------------------------------------------
struct RawSound { std::string name; Bytes samples; };   // signed 8-bit mono
bool decode_sounds(const Bytes& data, std::vector<RawSound>& out);

} // namespace jackraubbit
