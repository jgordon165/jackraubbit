// The `jazz` table: what the Lua game (scripts/) can ask of the engine.
// Images and fonts live here and are passed to Lua as integer ids; the
// current level's map, masks and tileset stay here too, so drawing and
// collision tests are quick.
#include <cctype>
#include "lua_api.h"
#ifdef JR_XENON_LAYOUT
extern "C" {
#include "xenon_platform.h"
}
#endif

#include <algorithm>
#include <cstring>
#include <map>
#include <memory>

#include "formats/fsx.h"
#include "formats/jazz.h"
#include "formats/scene.h"

namespace jackraubbit {

namespace {

Engine* E(lua_State* L) {
    return static_cast<Engine*>(lua_touserdata(L, lua_upvalueindex(1)));
}

std::vector<Image> g_images;            // id = index + 1
std::vector<Font> g_fonts;              // id = index + 1
std::vector<RawSound> g_raw_sounds;     // SOUNDS.000
bool g_sounds_loaded = false;
std::map<std::string, int> g_sound_ids; // "NAME@rate" -> audio id
std::string g_music_name;

// The level being played.
struct CurrentLevel {
    bool loaded = false;
    Level lv;
    Tileset ts;
    std::array<bool, 128> front{};      // events whose tiles are drawn over the sprites
};
CurrentLevel g_level;

int add_image(Image im) {
    g_images.push_back(std::move(im));
    return int(g_images.size());
}
const Image* image_arg(lua_State* L, int idx) {
    lua_Integer id = luaL_checkinteger(L, idx);
    if (id < 1 || id > lua_Integer(g_images.size())) return nullptr;
    return &g_images[size_t(id - 1)];
}
int add_font(Font f) {
    g_fonts.push_back(std::move(f));
    return int(g_fonts.size());
}
const Font* font_arg(lua_State* L, int idx) {
    lua_Integer id = luaL_checkinteger(L, idx);
    if (id < 1 || id > lua_Integer(g_fonts.size())) return nullptr;
    return &g_fonts[size_t(id - 1)];
}

void set_int(lua_State* L, const char* k, lua_Integer v) { lua_pushinteger(L, v); lua_setfield(L, -2, k); }
void set_str(lua_State* L, const char* k, const std::string& v) { lua_pushlstring(L, v.data(), v.size()); lua_setfield(L, -2, k); }
void set_pal(lua_State* L, const char* k, const Palette& p) {
    lua_pushlstring(L, reinterpret_cast<const char*>(p.data()), p.size());
    lua_setfield(L, -2, k);
}

// ---- data ------------------------------------------------------------------------

int l_have_data(lua_State* L) { lua_pushboolean(L, E(L)->data_error.empty()); return 1; }
int l_data_error(lua_State* L) { lua_pushstring(L, E(L)->data_error.c_str()); return 1; }
int l_data_dir(lua_State* L) { lua_pushstring(L, E(L)->data.dir().c_str()); return 1; }
int l_data_has(lua_State* L) { lua_pushboolean(L, E(L)->data.has(luaL_checkstring(L, 1))); return 1; }
// data_file(name) -> bytes | nil: an original file, whatever its case.
int l_data_file(lua_State* L) {
    auto* e = E(L);
    const char* name = luaL_checkstring(L, 1);
    if (!e->data.has(name)) { lua_pushnil(L); return 1; }
    Bytes b = e->data.read(name);
    lua_pushlstring(L, reinterpret_cast<const char*>(b.data()), b.size());
    return 1;
}
// can_exit() -> bool: whether Quit makes sense here (always on a PC; on the
// Xbox 360 only the .xex, which goes back to the dashboard).
int l_can_exit(lua_State* L) {
#ifdef JR_XENON_LAYOUT
    lua_pushboolean(L, xp_can_exit());
#else
    lua_pushboolean(L, 1);
#endif
    return 1;
}
// planet(ext) -> name | nil: the world's name in PLANET.<ext>.
int l_planet(lua_State* L) {
    auto* e = E(L);
    std::string n = "PLANET." + std::string(luaL_checkstring(L, 1));
    if (!e->data.has(n)) { lua_pushnil(L); return 1; }
    std::string name = decode_planet_name(e->data.read(n));
    lua_pushstring(L, name.c_str());
    return 1;
}

// ---- palette and screen ------------------------------------------------------------

// palette(str) sets the 256 colours (768 bytes, 8-bit RGB); palette() -> str.
int l_palette(lua_State* L) {
    auto* e = E(L);
    if (lua_gettop(L) >= 1) {
        size_t n = 0;
        const char* s = luaL_checklstring(L, 1, &n);
        if (n >= 768) std::memcpy(e->screen.pal.data(), s, 768);
        e->screen.palette_changed();
        return 0;
    }
    lua_pushlstring(L, reinterpret_cast<const char*>(e->screen.pal.data()), 768);
    return 1;
}
// palette_copy(src, from, first, count): colours from..from+count-1 of the
// palette string `src` into first..first+count-1 (wrapping in src at 256).
int l_palette_copy(lua_State* L) {
    auto* e = E(L);
    size_t n = 0;
    const char* s = luaL_checklstring(L, 1, &n);
    int from = int(luaL_checkinteger(L, 2)), first = int(luaL_checkinteger(L, 3)), count = int(luaL_checkinteger(L, 4));
    if (n < 768) return 0;
    for (int i = 0; i < count && first + i < 256; ++i) {
        int src = ((from + i) % 256 + 256) % 256;
        if (first + i < 0) continue;
        std::memcpy(e->screen.pal.data() + (first + i) * 3, s + src * 3, 3);
    }
    e->screen.palette_changed();
    return 0;
}
int l_palette_rgb(lua_State* L) {   // index -> r, g, b  (or set with r, g, b)
    auto& p = E(L)->screen.pal;
    int i = int(luaL_checkinteger(L, 1)) & 255;
    if (lua_gettop(L) >= 4) {
        for (int c = 0; c < 3; ++c) p[size_t(i * 3 + c)] = uint8_t(luaL_checkinteger(L, 2 + c));
        E(L)->screen.palette_changed();
        return 0;
    }
    for (int c = 0; c < 3; ++c) lua_pushinteger(L, p[size_t(i * 3 + c)]);
    return 3;
}
int l_fade(lua_State* L) {
    auto* e = E(L);
    if (lua_gettop(L) >= 1) e->screen.fade = float(luaL_checknumber(L, 1));
    lua_pushnumber(L, e->screen.fade);
    return 1;
}
int l_flash(lua_State* L) {
    auto* e = E(L);
    if (lua_gettop(L) >= 1) e->screen.flash = float(luaL_checknumber(L, 1));
    lua_pushnumber(L, e->screen.flash);
    return 1;
}
int l_clear(lua_State* L) { E(L)->screen.clear(uint8_t(luaL_optinteger(L, 1, 0))); return 0; }
int l_rect(lua_State* L) {
    E(L)->screen.rect(int(luaL_checkinteger(L, 1)), int(luaL_checkinteger(L, 2)),
                      int(luaL_checkinteger(L, 3)), int(luaL_checkinteger(L, 4)),
                      uint8_t(luaL_checkinteger(L, 5)));
    return 0;
}
int l_pixel(lua_State* L) {
    E(L)->screen.pixel(int(luaL_checkinteger(L, 1)), int(luaL_checkinteger(L, 2)), uint8_t(luaL_checkinteger(L, 3)));
    return 0;
}
int l_clip(lua_State* L) {   // clip() resets; clip(x, y, w, h)
    auto& c = E(L)->screen.clip;
    if (lua_gettop(L) == 0) { c = Clip{}; return 0; }
    int x = int(luaL_checkinteger(L, 1)), y = int(luaL_checkinteger(L, 2));
    c.x0 = std::max(0, x); c.y0 = std::max(0, y);
    c.x1 = std::min(kScreenW, x + int(luaL_checkinteger(L, 3)));
    c.y1 = std::min(kScreenH, y + int(luaL_checkinteger(L, 4)));
    return 0;
}
// sys_text(str, x, y [, color]) -> width: the built-in 5x8 font.
int l_sys_text(lua_State* L) {
    auto* e = E(L);
    int w = e->screen.sys_text(luaL_checkstring(L, 1), int(luaL_checkinteger(L, 2)), int(luaL_checkinteger(L, 3)),
                               uint8_t(luaL_optinteger(L, 4, 255)));
    lua_pushinteger(L, w);
    return 1;
}

// ---- images --------------------------------------------------------------------------

// image(id, x, y [, flip [, remap [, lut]]]): flip bit 0 = mirror, bit 1 = upside down.
// The image's own offsets are not applied (sprites: see anim drawing in Lua).
int l_image(lua_State* L) {
    auto* e = E(L);
    const Image* im = image_arg(L, 1);
    if (!im) return 0;
    size_t n = 0;
    const char* lut = lua_type(L, 6) == LUA_TSTRING ? lua_tolstring(L, 6, &n) : nullptr;
    e->screen.image(*im, int(luaL_checknumber(L, 2)), int(luaL_checknumber(L, 3)), int(luaL_optinteger(L, 4, 0)),
                    int(luaL_optinteger(L, 5, -1)), n == 256 ? reinterpret_cast<const uint8_t*>(lut) : nullptr);
    return 0;
}
int l_image_info(lua_State* L) {   // -> w, h, x_offset, y_offset | nil
    const Image* im = image_arg(L, 1);
    if (!im) { lua_pushnil(L); return 1; }
    lua_pushinteger(L, im->width); lua_pushinteger(L, im->height);
    lua_pushinteger(L, im->x_offset); lua_pushinteger(L, im->y_offset);
    return 4;
}

// script_file(name) -> bytes | nil: a file under scripts/ (Riff's sprites).
int l_script_file(lua_State* L) {
    auto* e = E(L);
    std::string name = luaL_checkstring(L, 1);
    if (name.find("..") != std::string::npos) { lua_pushnil(L); return 1; }
    Bytes b = read_file(fsx::join(e->scripts_dir, name));
    if (b.empty()) { lua_pushnil(L); return 1; }
    lua_pushlstring(L, reinterpret_cast<const char*>(b.data()), b.size());
    return 1;
}

// sheet_image(bytes, sheet_w, x, y, w, h [, key [, x_offset, y_offset]]) -> id:
// a rectangle of a paletted sheet (one byte a pixel) as an image.
int l_sheet_image(lua_State* L) {
    size_t n = 0;
    const char* s = luaL_checklstring(L, 1, &n);
    int sw = int(luaL_checkinteger(L, 2));
    int x = int(luaL_checkinteger(L, 3)), y = int(luaL_checkinteger(L, 4));
    int w = int(luaL_checkinteger(L, 5)), h = int(luaL_checkinteger(L, 6));
    Image im;
    im.width = std::max(0, w); im.height = std::max(0, h);
    im.key = int(luaL_optinteger(L, 7, kSpriteKey));
    im.x_offset = int(luaL_optinteger(L, 8, 0)); im.y_offset = int(luaL_optinteger(L, 9, 0));
    im.pixels.assign(size_t(im.width) * size_t(im.height), uint8_t(im.key < 0 ? 0 : im.key));
    for (int yy = 0; yy < im.height; ++yy)
        for (int xx = 0; xx < im.width; ++xx) {
            size_t src = size_t(y + yy) * size_t(sw) + size_t(x + xx);
            if (src < n) im.pixels[size_t(yy * im.width + xx)] = uint8_t(s[src]);
        }
    lua_pushinteger(L, add_image(std::move(im)));
    return 1;
}

// load_menu() -> {palette, background, highlight, difficulty_palette,
// difficulty, episode_palette, episodes = {ids}} | nil   (MENU.000)
int l_load_menu(lua_State* L) {
    auto* e = E(L);
    Menu m;
    if (!decode_menu(e->data.read("MENU.000"), m)) { lua_pushnil(L); return 1; }
    lua_createtable(L, 0, 8);
    set_pal(L, "palette", m.palette);
    set_int(L, "background", add_image(m.background));
    set_int(L, "highlight", add_image(m.highlight));
    set_pal(L, "difficulty_palette", m.difficulty_palette);
    set_int(L, "difficulty", add_image(m.difficulty));
    set_pal(L, "episode_palette", m.episode_palette);
    lua_createtable(L, int(m.episodes.size()), 0);
    for (size_t i = 0; i < m.episodes.size(); ++i) {
        lua_pushinteger(L, add_image(m.episodes[i]));
        lua_rawseti(L, -2, lua_Integer(i + 1));
    }
    lua_setfield(L, -2, "episodes");
    return 1;
}

// load_panel() -> {bar, ammo = {6 ids}, big_font, small_font} | nil   (PANEL.000)
int l_load_panel(lua_State* L) {
    auto* e = E(L);
    Panel p;
    if (!decode_panel(e->data.read("PANEL.000"), p)) { lua_pushnil(L); return 1; }
    lua_createtable(L, 0, 4);
    set_int(L, "bar", add_image(p.bar));
    lua_createtable(L, 6, 0);
    for (size_t i = 0; i < p.ammo.size(); ++i) { lua_pushinteger(L, add_image(p.ammo[i])); lua_rawseti(L, -2, lua_Integer(i + 1)); }
    lua_setfield(L, -2, "ammo");
    Font big, small;
    if (panel_font(p.raw, true, big)) set_int(L, "big_font", add_font(std::move(big)));
    if (panel_font(p.raw, false, small)) set_int(L, "small_font", add_font(std::move(small)));
    return 1;
}

// ---- fonts ------------------------------------------------------------------------------

// font(name) -> id | nil: an .0FN font, or FONTS.000 (the level font).
int l_font(lua_State* L) {
    auto* e = E(L);
    std::string name = luaL_checkstring(L, 1);
    Font f;
    Bytes b = e->data.read(name);
    std::string up = name;
    for (auto& c : up) c = char(std::toupper(static_cast<unsigned char>(c)));
    bool ok = up == "FONTS.000" ? decode_font_level(b, f) : decode_font_0fn(b, f);
    if (!ok) { lua_pushnil(L); return 1; }
    lua_pushinteger(L, add_font(std::move(f)));
    return 1;
}
// text(font, str, x, y [, remap [, lut]]) -> width. lut: a 256-byte string
// of replacement colours (the menus' highlighted entries).
int l_text(lua_State* L) {
    auto* e = E(L);
    const Font* f = font_arg(L, 1);
    if (!f) { lua_pushinteger(L, 0); return 1; }
    size_t n = 0;
    const char* lut = lua_type(L, 6) == LUA_TSTRING ? lua_tolstring(L, 6, &n) : nullptr;
    int w = e->screen.text(*f, luaL_checkstring(L, 2), int(luaL_checknumber(L, 3)), int(luaL_checknumber(L, 4)),
                           int(luaL_optinteger(L, 5, -1)), n == 256 ? reinterpret_cast<const uint8_t*>(lut) : nullptr);
    lua_pushinteger(L, w);
    return 1;
}
int l_text_size(lua_State* L) {   // -> width, line height
    const Font* f = font_arg(L, 1);
    if (!f) { lua_pushinteger(L, 0); lua_pushinteger(L, 0); return 2; }
    lua_pushinteger(L, Screen::text_width(*f, luaL_checkstring(L, 2)));
    lua_pushinteger(L, f->line);
    return 2;
}

// ---- levels -------------------------------------------------------------------------------

std::string ext3(int n) {
    std::string s = std::to_string(n);
    while (s.size() < 3) s = "0" + s;
    return s;
}

// load_level(name) -> level table | nil, error. Makes it the current level
// (its map, masks and tiles stay in the engine: tile(), mask_*(), draw_tiles()).
int l_load_level(lua_State* L) {
    auto* e = E(L);
    const std::string name = luaL_checkstring(L, 1);
    CurrentLevel cl;
    std::string err;
    if (!decode_level(e->data.read(name), cl.lv, &err)) {
        lua_pushnil(L); lua_pushstring(L, (name + ": " + err).c_str()); return 2;
    }
    const Level& lv = cl.lv;
    const std::string bext = lv.blocks_ext == "999" || lv.blocks_ext.empty() ? ext3(lv.world_num) : lv.blocks_ext;
    if (!decode_tileset(e->data.read("BLOCKS." + bext), cl.ts)) {
        lua_pushnil(L); lua_pushstring(L, ("BLOCKS." + bext + " could not be read").c_str()); return 2;
    }
    std::vector<Image> sprites;
    decode_sprites(e->data.read("SPRITES." + ext3(lv.world_num)), e->data.read("MAINCHAR.000"), sprites);
    for (int i = 0; i < 128; ++i) {
        int mv = i < kEvents ? lv.events[size_t(i)].movement : 0;
        cl.front[size_t(i)] = i == 124 || i == 125 || mv == 37 || mv == 38;
    }
    cl.loaded = true;
    g_level = std::move(cl);
    const Level& v = g_level.lv;

    lua_createtable(L, 0, 40);
    set_str(L, "name", name);
    set_int(L, "level", v.level_num); set_int(L, "world", v.world_num);
    set_str(L, "blocks", bext);
    set_int(L, "tiles", g_level.ts.count);
    set_pal(L, "palette", g_level.ts.palette);
    set_pal(L, "sky_palette", g_level.ts.sky);
    set_str(L, "music", v.music); set_str(L, "scene", v.scene);
    set_int(L, "start_x", v.start_x); set_int(L, "start_y", v.start_y);
    set_int(L, "next_level", v.next_level); set_int(L, "next_world", v.next_world);
    set_int(L, "jump_height", v.jump_height); set_int(L, "water_level", v.water_level);
    set_int(L, "anim_speed", v.anim_speed); set_int(L, "palette_effect", v.palette_effect);
    set_int(L, "sky_orb", v.sky_orb);
    set_int(L, "enemies_easy", v.enemies_easy); set_int(L, "enemies_hard", v.enemies_hard);
    set_int(L, "enemies_turbo", v.enemies_turbo); set_int(L, "items", v.items);
    auto ints = [&](const char* k, const int* p, size_t n) {
        lua_createtable(L, int(n), 0);
        for (size_t i = 0; i < n; ++i) { lua_pushinteger(L, p[i]); lua_rawseti(L, -2, lua_Integer(i)); }
        lua_setfield(L, -2, k);
    };
    // These tables are indexed from 0, as the original numbers them.
    ints("player_anims", v.player_anims.data(), v.player_anims.size());
    ints("misc_anims", v.misc_anims.data(), v.misc_anims.size());
    ints("level_sounds", v.level_sounds.data(), v.level_sounds.size());
    ints("level_anims", v.level_anims.data(), v.level_anims.size());
    // sprites[i] = image id (0-based, like the animations' frames)
    lua_createtable(L, int(sprites.size()), 0);
    for (size_t i = 0; i < sprites.size(); ++i) { lua_pushinteger(L, add_image(std::move(sprites[i]))); lua_rawseti(L, -2, lua_Integer(i)); }
    lua_setfield(L, -2, "sprites");
    lua_createtable(L, kAnims, 0);
    for (int i = 0; i < kAnims; ++i) {
        const AnimDef& a = v.anims[size_t(i)];
        lua_createtable(L, 0, 7);
        set_int(L, "shoot_x", a.shoot_x); set_int(L, "shoot_y", a.shoot_y);
        set_int(L, "accessory", a.accessory); set_int(L, "acc_x", a.acc_x); set_int(L, "acc_y", a.acc_y);
        set_int(L, "y_offset", a.y_offset);
        lua_createtable(L, int(a.frames.size()), 0);
        for (size_t f = 0; f < a.frames.size(); ++f) {
            lua_createtable(L, 0, 3);
            set_int(L, "sprite", a.frames[f].sprite); set_int(L, "dx", a.frames[f].dx); set_int(L, "dy", a.frames[f].dy);
            lua_rawseti(L, -2, lua_Integer(f + 1));
        }
        lua_setfield(L, -2, "frames");
        lua_rawseti(L, -2, i);
    }
    lua_setfield(L, -2, "anims");
    lua_createtable(L, kEvents, 0);
    for (int i = 0; i < kEvents; ++i) {
        const EventDef& d = v.events[size_t(i)];
        lua_createtable(L, 0, 28);
        set_int(L, "difficulty", d.difficulty); set_int(L, "reflection", d.reflection); set_int(L, "movement", d.movement);
        set_int(L, "anim_left", d.anim_left); set_int(L, "anim_right", d.anim_right);
        set_int(L, "anim_lfinish", d.anim_lfinish); set_int(L, "anim_rfinish", d.anim_rfinish);
        set_int(L, "anim_lshoot", d.anim_lshoot); set_int(L, "anim_rshoot", d.anim_rshoot);
        set_int(L, "magnitude", d.magnitude); set_int(L, "strength", d.strength); set_int(L, "modifier", d.modifier);
        set_int(L, "points", d.points); set_int(L, "bullet", d.bullet); set_int(L, "bullet_period", d.bullet_period);
        set_int(L, "speed", d.speed); set_int(L, "anim_speed", d.anim_speed); set_int(L, "sound", d.sound);
        set_int(L, "multi_a", d.multi_a); set_int(L, "multi_b", d.multi_b);
        set_int(L, "piece_size", d.piece_size); set_int(L, "pieces", d.pieces); set_int(L, "angle", d.angle);
        lua_pushlstring(L, reinterpret_cast<const char*>(d.raw.data()), d.raw.size());
        lua_setfield(L, -2, "raw");
        lua_rawseti(L, -2, i);
    }
    lua_setfield(L, -2, "events");
    lua_createtable(L, kPaths, 0);
    for (int i = 0; i < kPaths; ++i) {
        const PathDef& p = v.paths[size_t(i)];
        lua_createtable(L, 0, 2);
        ints("x", p.x.data(), p.x.size());
        ints("y", p.y.data(), p.y.size());
        lua_rawseti(L, -2, i);
    }
    lua_setfield(L, -2, "paths");
    lua_createtable(L, kSoundSlots, 0);
    for (int i = 0; i < kSoundSlots; ++i) {
        lua_createtable(L, 0, 2);
        set_str(L, "name", v.sounds[size_t(i)].name);
        set_int(L, "rate", v.sounds[size_t(i)].rate);
        lua_rawseti(L, -2, i);
    }
    lua_setfield(L, -2, "sounds");
    lua_createtable(L, int(v.bullets.size()), 0);
    for (size_t i = 0; i < v.bullets.size(); ++i) {
        lua_pushlstring(L, reinterpret_cast<const char*>(v.bullets[i].data()), v.bullets[i].size());
        lua_rawseti(L, -2, lua_Integer(i));
    }
    lua_setfield(L, -2, "bullets");
    return 1;
}

const Cell* cell_at(int tx, int ty) {
    if (!g_level.loaded || tx < 0 || ty < 0 || tx >= kLevelW || ty >= kLevelH) return nullptr;
    return &g_level.lv.grid[size_t(ty * kLevelW + tx)];
}

// tile(tx, ty) -> tile, bg, event (nil off the map)
int l_tile(lua_State* L) {
    const Cell* c = cell_at(int(luaL_checkinteger(L, 1)), int(luaL_checkinteger(L, 2)));
    if (!c) { lua_pushnil(L); return 1; }
    lua_pushinteger(L, c->tile); lua_pushinteger(L, c->bg); lua_pushinteger(L, c->event);
    return 3;
}
// set_tile(tx, ty [, tile [, event]]): change a cell (destroyed blocks).
int l_set_tile(lua_State* L) {
    const Cell* cc = cell_at(int(luaL_checkinteger(L, 1)), int(luaL_checkinteger(L, 2)));
    if (!cc) return 0;
    Cell* c = const_cast<Cell*>(cc);
    if (!lua_isnoneornil(L, 3)) c->tile = uint8_t(luaL_checkinteger(L, 3));
    if (!lua_isnoneornil(L, 4)) c->event = uint8_t(luaL_checkinteger(L, 4) & 127);
    return 0;
}

// The masks, in the original's 1/1024-pixel fixed point.
bool mask_bit(int tile, int64_t x, int64_t y) {
    const auto& m = g_level.lv.masks;
    if (tile < 0 || size_t(tile) >= m.size()) return false;
    return m[size_t(tile)][size_t(((y >> 9) & 56) + ((x >> 12) & 7))] != 0;
}
constexpr int64_t kMapWF = int64_t(kLevelW) << 15, kMapHF = int64_t(kLevelH) << 15;

// mask_up(x, y): solid for something moving up or sideways (event 122,
// one-way floors, isn't). Off the map is solid.
int l_mask_up(lua_State* L) {
    int64_t x = luaL_checkinteger(L, 1), y = luaL_checkinteger(L, 2);
    if (!g_level.loaded || x < 0 || y < 0 || x >= kMapWF || y >= kMapHF) { lua_pushboolean(L, 1); return 1; }
    const Cell& c = g_level.lv.grid[size_t((y >> 15) * kLevelW + (x >> 15))];
    lua_pushboolean(L, c.event != 122 && mask_bit(c.tile, x, y));
    return 1;
}
// mask_down(x, y): solid for something falling. Off the map is solid.
int l_mask_down(lua_State* L) {
    int64_t x = luaL_checkinteger(L, 1), y = luaL_checkinteger(L, 2);
    if (!g_level.loaded || x < 0 || y < 0 || x >= kMapWF || y >= kMapHF) { lua_pushboolean(L, 1); return 1; }
    const Cell& c = g_level.lv.grid[size_t((y >> 15) * kLevelW + (x >> 15))];
    lua_pushboolean(L, mask_bit(c.tile, x, y));
    return 1;
}
// spikes(x, y): a solid part of a spike cell (event 126)?
int l_spikes(lua_State* L) {
    int64_t x = luaL_checkinteger(L, 1), y = luaL_checkinteger(L, 2);
    if (!g_level.loaded || x < 0 || y < 0 || x >= kMapWF || y >= kMapHF) { lua_pushboolean(L, 0); return 1; }
    const Cell& c = g_level.lv.grid[size_t((y >> 15) * kLevelW + (x >> 15))];
    lua_pushboolean(L, c.event == 126 && mask_bit(c.tile, x, y));
    return 1;
}

// draw_tiles(view_x, view_y, layer, ticks [, view_h]): the map in pixels.
// layer 0: the cells behind the sprites (with their black backgrounds);
// layer 1: those in front, and the animated ones (event 123), which swap
// between two tiles every 64 ms of `ticks`.
int l_draw_tiles(lua_State* L) {
    auto* e = E(L);
    if (!g_level.loaded) return 0;
    const int vx = int(luaL_checkinteger(L, 1)), vy = int(luaL_checkinteger(L, 2));
    const int layer = int(luaL_checkinteger(L, 3));
    const lua_Integer ticks = luaL_optinteger(L, 4, 0);
    const int vh = int(luaL_optinteger(L, 5, kScreenH));
    const int tx0 = vx >> 5, ty0 = vy >> 5;
    const auto& ts = g_level.ts;
    const auto& ev = g_level.lv.events;
    auto tile_px = [&](int t) -> const uint8_t* {
        return t >= 0 && t < ts.count ? ts.pixels.data() + size_t(t) * 1024 : nullptr;
    };
    Screen& s = e->screen;
    for (int y = 0; y <= ((vh - 1) >> 5) + 1; ++y)
        for (int x = 0; x <= ((kScreenW - 1) >> 5) + 1; ++x) {
            const int dx = (x << 5) - (vx & 31), dy = (y << 5) - (vy & 31);
            const Cell* c = cell_at(tx0 + x, ty0 + y);
            if (layer == 0) {
                if (!c) { if (tx0 + x >= kLevelW || ty0 + y >= kLevelH) s.rect(dx, dy, 32, 32, 31); continue; }
                if (c->bg) s.rect(dx, dy, 32, 32, 31);
                if (!g_level.front[c->event])
                    if (const uint8_t* p = tile_px(c->tile)) s.tile(p, dx, dy, false);
            } else {
                if (!c) continue;
                if (c->event == 123 && c->event < kEvents) {
                    int t = (ticks & 64) ? ev[123].multi_b : ev[123].multi_a;
                    if (const uint8_t* p = tile_px(t)) s.tile(p, dx, dy, false);
                }
                if (g_level.front[c->event])
                    if (const uint8_t* p = tile_px(c->tile)) s.tile(p, dx, dy, false);
            }
        }
    return 0;
}
// draw_tile(tile, x, y): one tile of the current tileset (the sky's orb).
int l_draw_tile(lua_State* L) {
    auto* e = E(L);
    int t = int(luaL_checkinteger(L, 1));
    if (!g_level.loaded || t < 0 || t >= g_level.ts.count) return 0;
    e->screen.tile(g_level.ts.pixels.data() + size_t(t) * 1024, int(luaL_checkinteger(L, 2)), int(luaL_checkinteger(L, 3)), false);
    return 0;
}

// ---- scenes and planets ----------------------------------------------------------------

struct LoadedScene {
    Scene scene;
    Bytes scratch;   // the animation's picture so far, 320x200
};
std::vector<std::unique_ptr<LoadedScene>> g_scenes;   // id = index + 1

// load_scene(name) -> table | nil, error: a .0SC cutscene (docs/formats.md).
// Its pictures become image ids; texts are glyph strings for text_raw().
int l_load_scene(lua_State* L) {
    auto* e = E(L);
    std::string name = luaL_checkstring(L, 1);
    auto ls = std::make_unique<LoadedScene>();
    std::string err;
    if (!e->data.has(name) || !decode_scene(e->data.read(name), ls->scene, &err)) {
        lua_pushnil(L); lua_pushstring(L, (name + ": " + (err.empty() ? "not found" : err)).c_str()); return 2;
    }
    ls->scratch.assign(size_t(kSceneW) * kSceneH, 0);
    const Scene& sc = ls->scene;
    g_scenes.push_back(std::move(ls));
    lua_createtable(L, 0, 6);
    set_int(L, "id", lua_Integer(g_scenes.size()));
    lua_createtable(L, 0, int(sc.palettes.size()));
    for (const auto& [id, pal] : sc.palettes) {
        lua_pushlstring(L, reinterpret_cast<const char*>(pal.data()), pal.size());
        lua_rawseti(L, -2, id);
    }
    lua_setfield(L, -2, "palettes");
    lua_createtable(L, 0, int(sc.images.size()));
    for (const auto& [id, im] : sc.images) { lua_pushinteger(L, add_image(im)); lua_rawseti(L, -2, id); }
    lua_setfield(L, -2, "images");
    lua_createtable(L, 0, int(sc.fonts.size()));
    for (const auto& [id, f] : sc.fonts) { lua_pushstring(L, f.c_str()); lua_rawseti(L, -2, id); }
    lua_setfield(L, -2, "fonts");
    lua_createtable(L, 0, int(sc.anims.size()));
    for (const auto& [id, a] : sc.anims) {
        lua_createtable(L, 0, 4);
        set_int(L, "frames", lua_Integer(a.frames.size()));
        lua_pushboolean(L, a.has_background); lua_setfield(L, -2, "has_background");
        lua_pushboolean(L, a.reverse); lua_setfield(L, -2, "reverse");
        lua_createtable(L, int(a.sounds.size()), 0);
        for (size_t i = 0; i < a.sounds.size(); ++i) { lua_pushstring(L, a.sounds[i].c_str()); lua_rawseti(L, -2, lua_Integer(i + 1)); }
        lua_setfield(L, -2, "sounds");
        lua_rawseti(L, -2, id);
    }
    lua_setfield(L, -2, "anims");
    lua_createtable(L, int(sc.pages.size()), 0);
    for (size_t i = 0; i < sc.pages.size(); ++i) {
        const ScenePage& pg = sc.pages[i];
        lua_createtable(L, 0, 12);
        set_int(L, "palette", pg.palette); set_int(L, "anim", pg.anim); set_int(L, "anim_speed", pg.anim_speed);
        set_int(L, "anim_loops", pg.anim_loops); set_int(L, "next_after_anim", pg.next_after_anim);
        set_int(L, "time", pg.time); set_int(L, "fade", pg.fade); set_int(L, "transition", pg.transition);
        set_str(L, "music", pg.music);
        lua_pushboolean(L, pg.stop_music); lua_setfield(L, -2, "stop_music");
        lua_pushboolean(L, pg.yes_no); lua_setfield(L, -2, "yes_no");
        lua_createtable(L, int(pg.backgrounds.size()), 0);
        for (size_t b = 0; b < pg.backgrounds.size(); ++b) {
            lua_createtable(L, 0, 3);
            set_int(L, "x", pg.backgrounds[b][0]); set_int(L, "y", pg.backgrounds[b][1]); set_int(L, "image", pg.backgrounds[b][2]);
            lua_rawseti(L, -2, lua_Integer(b + 1));
        }
        lua_setfield(L, -2, "backgrounds");
        lua_createtable(L, int(pg.texts.size()), 0);
        for (size_t t = 0; t < pg.texts.size(); ++t) {
            const SceneText& st = pg.texts[t];
            lua_createtable(L, 0, 12);
            lua_pushlstring(L, reinterpret_cast<const char*>(st.text.data()), st.text.size()); lua_setfield(L, -2, "text");
            set_int(L, "align", st.alignment); set_int(L, "font", st.font);
            set_int(L, "x", st.x); set_int(L, "y", st.y);
            set_int(L, "rect_x", st.rect_x); set_int(L, "rect_y", st.rect_y); set_int(L, "rect_w", st.rect_w); set_int(L, "rect_h", st.rect_h);
            set_int(L, "extra_line", st.extra_line); set_int(L, "colour", st.colour); set_int(L, "shadow", st.shadow);
            lua_rawseti(L, -2, lua_Integer(t + 1));
        }
        lua_setfield(L, -2, "texts");
        lua_rawseti(L, -2, lua_Integer(i + 1));
    }
    lua_setfield(L, -2, "pages");
    return 1;
}

// scene_anim(scene, anim, n) -> drawn, sound: n = 0 starts the animation
// over from its background; n >= 1 adds frame n; n < 0 changes nothing. The
// picture so far is drawn full screen. sound: the frame's sound (1-based in the anim's list), or 0.
int l_scene_anim(lua_State* L) {
    auto* e = E(L);
    lua_Integer sid = luaL_checkinteger(L, 1);
    int aid = int(luaL_checkinteger(L, 2));
    lua_Integer n = luaL_checkinteger(L, 3);
    if (sid < 1 || sid > lua_Integer(g_scenes.size())) { lua_pushboolean(L, 0); lua_pushinteger(L, 0); return 2; }
    LoadedScene& ls = *g_scenes[size_t(sid - 1)];
    auto it = ls.scene.anims.find(aid);
    if (it == ls.scene.anims.end()) { lua_pushboolean(L, 0); lua_pushinteger(L, 0); return 2; }
    const SceneAnim& a = it->second;
    int sound = 0;
    if (n == 0) {
        if (a.has_background) ls.scratch = a.background;
        else std::fill(ls.scratch.begin(), ls.scratch.end(), uint8_t(0));
    } else if (n > 0 && n <= lua_Integer(a.frames.size())) {
        apply_scene_frame(a.frames[size_t(n - 1)], ls.scratch.data());
        sound = a.frames[size_t(n - 1)].sound;
    }
    std::copy(ls.scratch.begin(), ls.scratch.end(), e->screen.px.begin());
    lua_pushboolean(L, 1);
    lua_pushinteger(L, sound);
    return 2;
}

// text_raw(font, glyphs, x, y [, add [, remap]]) -> x after: a scene's text,
// whose bytes are glyph numbers. add: added to every glyph colour; remap:
// every glyph pixel that colour (shadows).
int l_text_raw(lua_State* L) {
    auto* e = E(L);
    const Font* f = font_arg(L, 1);
    size_t n = 0;
    const char* s = luaL_checklstring(L, 2, &n);
    int x = int(luaL_checknumber(L, 3)), y = int(luaL_checknumber(L, 4));
    int add = int(luaL_optinteger(L, 5, 0)), remap = int(luaL_optinteger(L, 6, -1));
    if (!f) { lua_pushinteger(L, x); return 1; }
    uint8_t lut[256];
    for (int i = 0; i < 256; ++i) lut[i] = uint8_t(i + add);
    for (size_t i = 0; i < n; ++i) {
        size_t g = uint8_t(s[i]);
        if (g >= f->glyphs.size()) { x += f->space; continue; }
        const Image& im = f->glyphs[g];
        e->screen.image(im, x, y, 0, remap, add ? lut : nullptr);
        x += im.width + 1;
    }
    lua_pushinteger(L, x);
    return 1;
}
int l_text_raw_width(lua_State* L) {
    const Font* f = font_arg(L, 1);
    size_t n = 0;
    const char* s = luaL_checklstring(L, 2, &n);
    int w = 0;
    if (f) for (size_t i = 0; i < n; ++i) {
        size_t g = uint8_t(s[i]);
        w += g >= f->glyphs.size() ? f->space : f->glyphs[g].width + 1;
    }
    lua_pushinteger(L, w);
    lua_pushinteger(L, f ? f->line : 0);
    return 2;
}

// load_planet(ext) -> {id, name, palette, image} | nil   (PLANET.<ext>)
int l_load_planet(lua_State* L) {
    auto* e = E(L);
    std::string n = "PLANET." + std::string(luaL_checkstring(L, 1));
    Planet p;
    if (!e->data.has(n) || !decode_planet(e->data.read(n), p)) { lua_pushnil(L); return 1; }
    lua_createtable(L, 0, 4);
    set_int(L, "id", p.id);
    set_str(L, "name", p.name);
    set_pal(L, "palette", p.palette);
    set_int(L, "image", add_image(p.image));
    return 1;
}

// image_scaled(id, cx, cy, scale): centred on (cx, cy), `scale` times its size.
int l_image_scaled(lua_State* L) {
    auto* e = E(L);
    const Image* im = image_arg(L, 1);
    if (!im || im->empty()) return 0;
    int cx = int(luaL_checknumber(L, 2)), cy = int(luaL_checknumber(L, 3));
    double sc = luaL_checknumber(L, 4);
    if (sc <= 0.0) return 0;
    int w = int(im->width * sc), h = int(im->height * sc);
    int x0 = cx - w / 2, y0 = cy - h / 2;
    Screen& s = e->screen;
    for (int y = std::max(0, s.clip.y0 - y0); y < h && y0 + y < s.clip.y1; ++y) {
        int sy = std::min(im->height - 1, int(y / sc));
        for (int x = std::max(0, s.clip.x0 - x0); x < w && x0 + x < s.clip.x1; ++x) {
            int sx = std::min(im->width - 1, int(x / sc));
            uint8_t v = im->pixels[size_t(sy * im->width + sx)];
            if (int(v) != im->key) s.px[size_t((y0 + y) * kScreenW + x0 + x)] = v;
        }
    }
    return 0;
}

// dissolve(a, b, x, y, t): image a turning into image b (same size) at (x, y),
// t from 0 (all a) to 1 (all b), pixel by pixel in a fixed scattered order.
int l_dissolve(lua_State* L) {
    auto* e = E(L);
    const Image* a = image_arg(L, 1);
    const Image* b = image_arg(L, 2);
    if (!a || !b) return 0;
    int x = int(luaL_checknumber(L, 3)), y = int(luaL_checknumber(L, 4));
    int sx = int(luaL_optinteger(L, 6, 0)), sy = int(luaL_optinteger(L, 7, 0));
    int sx2 = int(luaL_optinteger(L, 8, sx)), sy2 = int(luaL_optinteger(L, 9, sy));
    int w = int(luaL_optinteger(L, 10, a->width)), h = int(luaL_optinteger(L, 11, a->height));
    const int threshold = int(std::clamp(luaL_checknumber(L, 5), 0.0, 1.0) * 256.0);
    Screen& s = e->screen;
    for (int yy = 0; yy < h; ++yy)
        for (int xx = 0; xx < w; ++xx) {
            // A scattered order (a 16x16 hash), so the change speckles in.
            uint32_t hsh = uint32_t(xx * 73856093u) ^ uint32_t(yy * 19349663u);
            hsh = (hsh ^ (hsh >> 13)) * 0x5bd1e995u;
            bool use_b = int((hsh >> 24) & 255) < threshold;
            const Image* im = use_b ? b : a;
            int ix = (use_b ? sx2 : sx) + xx, iy = (use_b ? sy2 : sy) + yy;
            if (ix < 0 || iy < 0 || ix >= im->width || iy >= im->height) continue;
            uint8_t v = im->pixels[size_t(iy * im->width + ix)];
            if (int(v) == im->key) continue;
            s.pixel(x + xx, y + yy, v);
        }
    return 0;
}

// ---- sound -------------------------------------------------------------------------------

// sound(name, rate) -> id | nil: SOUNDS.000's effect `name`, played at `rate` Hz.
int l_sound(lua_State* L) {
    auto* e = E(L);
    std::string name = luaL_checkstring(L, 1);
    int rate = int(luaL_optinteger(L, 2, 11025));
    if (name.empty() || rate <= 0) { lua_pushnil(L); return 1; }
    std::string key = name + "@" + std::to_string(rate);
    auto it = g_sound_ids.find(key);
    if (it != g_sound_ids.end()) { lua_pushinteger(L, it->second); return 1; }
    if (!g_sounds_loaded) {
        decode_sounds(e->data.read("SOUNDS.000"), g_raw_sounds);
        g_sounds_loaded = true;
    }
    int id = -1;
    for (const auto& r : g_raw_sounds)
        if (r.name == name) {
            Sound s;
            s.rate = rate;
            s.samples.reserve(r.samples.size());
            for (uint8_t v : r.samples) s.samples.push_back(int8_t(v));
            id = e->audio.add(std::move(s));
            break;
        }
    g_sound_ids[key] = id;
    if (id < 0) lua_pushnil(L); else lua_pushinteger(L, id);
    return 1;
}
int l_sound_names(lua_State* L) {
    auto* e = E(L);
    if (!g_sounds_loaded) { decode_sounds(e->data.read("SOUNDS.000"), g_raw_sounds); g_sounds_loaded = true; }
    lua_createtable(L, int(g_raw_sounds.size()), 0);
    for (size_t i = 0; i < g_raw_sounds.size(); ++i) { lua_pushstring(L, g_raw_sounds[i].name.c_str()); lua_rawseti(L, -2, lua_Integer(i + 1)); }
    return 1;
}
int l_play(lua_State* L) {
    auto* e = E(L);
    if (e->audio_ok && !lua_isnoneornil(L, 1))
        e->audio.play(int(luaL_checkinteger(L, 1)), float(luaL_optnumber(L, 2, 1.0)), float(luaL_optnumber(L, 3, 0.0)));
    return 0;
}
int l_sound_playing(lua_State* L) {
    auto* e = E(L);
    lua_pushboolean(L, e->audio_ok && !lua_isnoneornil(L, 1) && e->audio.playing(int(luaL_checkinteger(L, 1))));
    return 1;
}
int l_volume(lua_State* L) {
    auto* e = E(L);
    if (lua_gettop(L) >= 1) e->audio.master = float(luaL_checknumber(L, 1));
    lua_pushnumber(L, e->audio.master);
    return 1;
}
int l_stop_sounds(lua_State* L) { E(L)->audio.stop_all(); return 0; }

// music(name [, loop = true]) -> ok: a PSM song from the data folder. The
// song already playing is left running.
int l_music(lua_State* L) {
    auto* e = E(L);
    std::string name = luaL_checkstring(L, 1);
    for (auto& c : name) c = char(std::toupper(static_cast<unsigned char>(c)));
    bool loop = lua_isnoneornil(L, 2) ? true : lua_toboolean(L, 2);
    if (!e->audio_ok) { lua_pushboolean(L, false); return 1; }
    if (g_music_name == name && e->audio.music_playing()) { lua_pushboolean(L, true); return 1; }
    Bytes mod = e->data.read(name);
    bool ok = !mod.empty() && e->audio.play_music(mod, loop);
    g_music_name = ok ? name : "";
    lua_pushboolean(L, ok);
    return 1;
}
int l_music_stop(lua_State* L) {
    auto* e = E(L);
    if (e->audio_ok) e->audio.stop_music();
    g_music_name.clear();
    return 0;
}
int l_music_volume(lua_State* L) {
    auto* e = E(L);
    if (lua_gettop(L) >= 1) e->audio.music_volume = float(luaL_checknumber(L, 1));
    lua_pushnumber(L, e->audio.music_volume);
    return 1;
}
int l_music_playing(lua_State* L) {
    auto* e = E(L);
    lua_pushstring(L, e->audio_ok && e->audio.music_playing() ? g_music_name.c_str() : "");
    return 1;
}

// ---- input / system -----------------------------------------------------------------

int l_held(lua_State* L) { lua_pushboolean(L, E(L)->input.held(luaL_checkstring(L, 1))); return 1; }
int l_pressed(lua_State* L) { lua_pushboolean(L, E(L)->input.pressed(luaL_checkstring(L, 1))); return 1; }
// music_tempo(t): the music's tempo as a multiple of the original's (1.0).
int l_music_tempo(lua_State* L) {
    double t = luaL_checknumber(L, 1);
    E(L)->audio.set_music_tempo(float(t < 0.5 ? 0.5 : t > 2.0 ? 2.0 : t));
    return 0;
}

// smooth(on): draw every displayed frame (smooth motion); alpha() -> 0..1,
// how far the clock is past the last tick, for placing things between ticks.
int l_smooth(lua_State* L) { E(L)->smooth = lua_toboolean(L, 1) != 0; return 0; }
int l_alpha(lua_State* L) { lua_pushnumber(L, E(L)->alpha); return 1; }

int l_typed(lua_State* L) { lua_pushstring(L, E(L)->input.text.c_str()); return 1; }

// key_down() -> name | nil: the first key pressed this tick (key setup).
int l_key_down(lua_State* L) {
    const auto& k = E(L)->input.key_down;
    if (k.empty()) lua_pushnil(L); else lua_pushstring(L, k.c_str());
    return 1;
}

// The Xbox 360 controller's own buttons (Input::pad_*): pad_held(b),
// pad_pressed(b), pad_button() -> the first pressed this tick or nil,
// pad_take({b, ...}) (those buttons stop also being keys).
int l_pad_held(lua_State* L) {
    lua_pushboolean(L, E(L)->input.pad_held(luaL_checkstring(L, 1), int(luaL_optinteger(L, 2, 0))));
    return 1;
}
int l_pad_pressed(lua_State* L) {
    lua_pushboolean(L, E(L)->input.pad_pressed(luaL_checkstring(L, 1), int(luaL_optinteger(L, 2, 0))));
    return 1;
}
// pad_keys_first_only(on): co-op, only the first pad also makes keys.
int l_pad_keys_first_only(lua_State* L) { E(L)->input.pad_keys_first_only(lua_toboolean(L, 1) != 0); return 0; }
int l_pad_button(lua_State* L) {
    std::string b = E(L)->input.pad_first();
    if (b.empty()) lua_pushnil(L); else lua_pushstring(L, b.c_str());
    return 1;
}
int l_pad_take(lua_State* L) {
    std::vector<std::string> list;
    if (lua_istable(L, 1)) {
        lua_Integer n = luaL_len(L, 1);
        for (lua_Integer i = 1; i <= n; ++i) {
            lua_geti(L, 1, i);
            if (lua_isstring(L, -1)) list.emplace_back(lua_tostring(L, -1));
            lua_pop(L, 1);
        }
    }
    E(L)->input.pad_take(list);
    return 0;
}

int l_mouse(lua_State* L) {   // -> x, y, dx, dy, moved
    auto& in = E(L)->input;
    lua_pushinteger(L, in.mouse_x); lua_pushinteger(L, in.mouse_y);
    lua_pushinteger(L, in.mouse_dx); lua_pushinteger(L, in.mouse_dy);
    lua_pushboolean(L, in.mouse_moved);
    return 5;
}

int l_grab_mouse(lua_State* L) {
    SDL_SetRelativeMouseMode(lua_toboolean(L, 1) ? SDL_TRUE : SDL_FALSE);
    return 0;
}

int l_tick_rate(lua_State* L) {
    auto* e = E(L);
    if (lua_gettop(L) >= 1) e->tick_rate = std::max(1, int(luaL_checkinteger(L, 1)));
    lua_pushinteger(L, e->tick_rate);
    return 1;
}

int l_quit(lua_State* L) { E(L)->quit = true; return 0; }
int l_fullscreen(lua_State* L) { E(L)->window.toggle_fullscreen(); return 0; }
int l_headless(lua_State* L) { lua_pushboolean(L, E(L)->window.headless()); return 1; }
int l_message(lua_State* L) {   // message(title, text): native dialog (works without game data)
    if (!E(L)->window.headless())
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, luaL_checkstring(L, 1), luaL_checkstring(L, 2), nullptr);
    return 0;
}
int l_screenshot(lua_State* L) {   // screenshot(path) -> ok  (BMP of the 320x200 screen)
    auto* e = E(L);
    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, kScreenW, kScreenH, 8, SDL_PIXELFORMAT_INDEX8);
    if (!s) { lua_pushboolean(L, false); return 1; }
    SDL_Color c[256];
    for (int i = 0; i < 256; ++i) c[i] = {e->screen.pal[size_t(i * 3)], e->screen.pal[size_t(i * 3 + 1)], e->screen.pal[size_t(i * 3 + 2)], 255};
    SDL_SetPaletteColors(s->format->palette, c, 0, 256);
    for (int y = 0; y < kScreenH; ++y)
        std::memcpy(static_cast<uint8_t*>(s->pixels) + y * s->pitch, e->screen.px.data() + y * kScreenW, kScreenW);
    bool ok = SDL_SaveBMP(s, luaL_checkstring(L, 1)) == 0;
    SDL_FreeSurface(s);
    lua_pushboolean(L, ok);
    return 1;
}
int l_millis(lua_State* L) { lua_pushinteger(L, lua_Integer(SDL_GetTicks64())); return 1; }

int l_save_file(lua_State* L) {   // save_file(name, string) -> ok  (in the user pref dir)
    size_t n;
    const char* name = luaL_checkstring(L, 1);
    const char* data = luaL_checklstring(L, 2, &n);
    char* dir = SDL_GetPrefPath("Jackraubbit", "Jackraubbit");
    bool ok = false;
    if (dir) {
        std::string p = std::string(dir) + name;
        SDL_free(dir);
        if (FILE* f = std::fopen(p.c_str(), "wb")) { ok = std::fwrite(data, 1, n, f) == n; std::fclose(f); }
    }
    lua_pushboolean(L, ok);
    return 1;
}

int l_load_file(lua_State* L) {
    const char* name = luaL_checkstring(L, 1);
    char* dir = SDL_GetPrefPath("Jackraubbit", "Jackraubbit");
    if (!dir) { lua_pushnil(L); return 1; }
    std::string p = std::string(dir) + name;
    SDL_free(dir);
    FILE* f = std::fopen(p.c_str(), "rb");
    if (!f) { lua_pushnil(L); return 1; }
    std::string s;
    char buf[4096];
    size_t r;
    while ((r = std::fread(buf, 1, sizeof buf, f)) > 0) s.append(buf, r);
    std::fclose(f);
    lua_pushlstring(L, s.data(), s.size());
    return 1;
}

}  // namespace

void register_lua_api(lua_State* L, Engine* e) {
    static const luaL_Reg fns[] = {
        {"have_data", l_have_data}, {"data_error", l_data_error}, {"data_dir", l_data_dir}, {"data_has", l_data_has},
        {"data_file", l_data_file}, {"planet", l_planet},
        {"palette", l_palette}, {"palette_copy", l_palette_copy}, {"palette_rgb", l_palette_rgb},
        {"fade", l_fade}, {"flash", l_flash},
        {"clear", l_clear}, {"rect", l_rect}, {"pixel", l_pixel}, {"clip", l_clip}, {"sys_text", l_sys_text},
        {"image", l_image}, {"image_info", l_image_info}, {"script_file", l_script_file}, {"sheet_image", l_sheet_image},
        {"load_menu", l_load_menu}, {"load_panel", l_load_panel},
        {"load_scene", l_load_scene}, {"scene_anim", l_scene_anim}, {"text_raw", l_text_raw}, {"text_raw_width", l_text_raw_width},
        {"load_planet", l_load_planet}, {"image_scaled", l_image_scaled}, {"dissolve", l_dissolve},
        {"font", l_font}, {"text", l_text}, {"text_size", l_text_size},
        {"load_level", l_load_level}, {"tile", l_tile}, {"set_tile", l_set_tile},
        {"mask_up", l_mask_up}, {"mask_down", l_mask_down}, {"spikes", l_spikes},
        {"draw_tiles", l_draw_tiles}, {"draw_tile", l_draw_tile},
        {"sound", l_sound}, {"sound_names", l_sound_names}, {"play", l_play}, {"sound_playing", l_sound_playing},
        {"volume", l_volume}, {"stop_sounds", l_stop_sounds},
        {"music", l_music}, {"music_stop", l_music_stop}, {"music_volume", l_music_volume},
        {"music_playing", l_music_playing}, {"music_tempo", l_music_tempo},
        {"held", l_held}, {"pressed", l_pressed}, {"typed", l_typed}, {"smooth", l_smooth}, {"alpha", l_alpha},
        {"key_down", l_key_down},
        {"pad_held", l_pad_held}, {"pad_pressed", l_pad_pressed}, {"pad_button", l_pad_button}, {"pad_take", l_pad_take},
        {"pad_keys_first_only", l_pad_keys_first_only},
        {"mouse", l_mouse}, {"grab_mouse", l_grab_mouse},
        {"tick_rate", l_tick_rate}, {"quit", l_quit}, {"can_exit", l_can_exit}, {"fullscreen", l_fullscreen},
        {"headless", l_headless}, {"millis", l_millis}, {"message", l_message}, {"screenshot", l_screenshot},
        {"save_file", l_save_file}, {"load_file", l_load_file},
        {nullptr, nullptr}};
    lua_newtable(L);
    lua_pushlightuserdata(L, e);
    luaL_setfuncs(L, fns, 1);
    lua_pushstring(L, JR_VERSION); lua_setfield(L, -2, "version");
    // "xenon" on the Xbox 360 (a controller, no keyboard or mouse), else "pc".
#ifdef JR_XENON_LAYOUT
    lua_pushstring(L, "xenon");
#else
    lua_pushstring(L, "pc");
#endif
    lua_setfield(L, -2, "platform");
    lua_pushinteger(L, kScreenW); lua_setfield(L, -2, "W");
    lua_pushinteger(L, kScreenH); lua_setfield(L, -2, "H");
    lua_setglobal(L, "jazz");
}

} // namespace jackraubbit
