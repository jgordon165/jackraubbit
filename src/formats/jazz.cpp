#include "formats/jazz.h"

#include <algorithm>
#include <cstring>

namespace jackraubbit {

namespace {

Image make_image(int w, int h, Bytes px, int key = -1) {
    Image im;
    im.width = w;
    im.height = h;
    im.key = key;
    px.resize(size_t(std::max(0, w * h)), 0);
    im.pixels = std::move(px);
    return im;
}

// A masked sprite's pixels: a mask of one bit per pixel (four to a byte, in
// the low bits), in plane order like the pixels; then one byte for each
// pixel the mask sets, in plane order. The rest are `key`.
Bytes masked_pixels(Reader& r, size_t length, uint8_t key) {
    Bytes mask(length, 0), planar(length, key);
    uint8_t m = 0;
    for (size_t i = 0; i < length; ++i) {
        if (!(i & 3)) m = r.u8();
        mask[i] = uint8_t((m >> (i & 3)) & 1);
    }
    // The mask is in linear order; the pixel bytes come in plane order.
    const size_t q = length / 4;
    Bytes planar_mask(length, 0);
    for (size_t i = 0; i < length; ++i) {
        size_t dst = (i >> 2) + (i & 3) * q;
        if (dst < length) planar_mask[dst] = mask[i];
    }
    for (size_t i = 0; i < length; ++i) {
        if (!planar_mask[i]) continue;
        // A drawn pixel is never the key colour (the original skips them).
        uint8_t v = key;
        while (v == key && !r.eof()) v = r.u8();
        planar[i] = v;
    }
    return unplane(planar);
}

// One sprite record at the reader's position (not a 0xFF placeholder).
Image read_sprite(Reader& r) {
    int width = r.u16() << 2;
    int height = r.u16();
    r.skip(2);
    int mask_offset = r.u16();
    size_t pos = size_t(r.u16()) << 2;
    if (width <= 0 || width > 320 || height <= 0 || height > 200) return {};
    if (mask_offset) {
        ++height;
        r.skip(mask_offset);
        pos += r.tell() + size_t(width >> 2) * size_t(height);
        Bytes px = masked_pixels(r, size_t(width * height), kSpriteKey);
        r.seek(pos);
        return make_image(width, height, std::move(px), kSpriteKey);
    }
    Bytes px = unplane(r.block(size_t(width * height)));
    return make_image(width, height, std::move(px), kSpriteKey);
}

}  // namespace

// ---- Tileset ---------------------------------------------------------------------

bool decode_tileset(const Bytes& data, Tileset& out) {
    Reader r(data);
    out = Tileset{};
    out.palette = r.palette();
    out.sky = r.palette();
    r.skip_rle();   // a second sky palette (the sky's alternate colours)
    for (int set = 0; set < 4 && !r.eof(); ++set) {
        std::string marker = r.str(2);
        if (marker == "ok") {
            for (int t = 0; t < 60; ++t) {
                Bytes tile = r.rle(kTile * kTile);
                out.pixels.insert(out.pixels.end(), tile.begin(), tile.end());
                ++out.count;
            }
        } else if (marker != "  ") {
            break;
        }
    }
    return r.ok() && out.count > 0;
}

// ---- Level -------------------------------------------------------------------------

bool decode_level(const Bytes& data, Level& out, std::string* err) {
    auto fail = [&](const char* m) { if (err) *err = m; return false; };
    if (data.size() < 64 || data[0] != 'D' || data[1] != 'D' || data[2] != 0x1A) return fail("not a level (no DD header)");
    Reader r(data);
    out = Level{};

    // First pass: the header fields after the eight leading blocks.
    r.seek(39);
    for (int i = 0; i < 8; ++i) r.skip_rle();
    r.skip(598);
    r.skip_rle();
    r.skip(4);
    r.skip_rle();
    r.skip_rle();
    r.skip(25);
    r.skip_rle();
    r.skip(3);
    out.level_num = r.u8() ^ 210;
    out.world_num = r.u8() ^ 4;
    out.enemies_easy = r.u16();
    out.enemies_hard = r.u16();
    out.enemies_turbo = r.u16();
    out.items = r.u16();
    out.blocks_ext = r.pstr(3);
    if (!r.ok()) return fail("level header cut short");

    // Second pass: the blocks themselves.
    r.seek(39);
    {
        // The map, column by column: per cell the tile, then a byte with the
        // "background" flag in bit 7 and the event in the low 7 bits.
        Bytes g = r.rle(kLevelW * kLevelH * 2);
        for (int x = 0; x < kLevelW; ++x)
            for (int y = 0; y < kLevelH; ++y) {
                size_t i = size_t((y + x * kLevelH) << 1);
                Cell& c = out.grid[size_t(y * kLevelW + x)];
                c.tile = g[i];
                c.bg = uint8_t(g[i + 1] >> 7);
                c.event = uint8_t(g[i + 1] & 127);
            }
    }
    r.skip_rle();   // (unknown: a second map layer, always the same size)
    {
        // Tile masks: 8 bytes a tile, a byte a row of eight 4x4-pixel cells.
        const int masks = (60 * 4 + 16);
        Bytes m = r.rle(size_t(masks << 3));
        out.masks.assign(size_t(masks), {});
        for (int t = 0; t < masks; ++t)
            for (int y = 0; y < 8; ++y)
                for (int x = 0; x < 8; ++x)
                    out.masks[size_t(t)][size_t(y * 8 + x)] = uint8_t((m[size_t(t * 8 + y)] >> x) & 1);
    }
    {
        Bytes p = r.rle(size_t(kPaths << 9));
        for (int t = 0; t < kPaths; ++t) {
            const size_t b = size_t(t << 9);
            int len = p[b] | (p[b + 1] << 8);
            len = std::clamp(len, 1, 254);
            for (int i = 0; i < len; ++i) {
                out.paths[size_t(t)].x.push_back(int(int8_t(p[b + size_t(i * 2 + 3)])) << 2);
                out.paths[size_t(t)].y.push_back(int(int8_t(p[b + size_t(i * 2 + 2)])));
            }
        }
    }
    {
        Bytes e = r.rle(kEvents * kEventLen);
        for (int i = 0; i < kEvents; ++i) {
            const uint8_t* b = e.data() + i * kEventLen;
            EventDef& d = out.events[size_t(i)];
            std::memcpy(d.raw.data(), b, kEventLen);
            d.difficulty = b[0];
            d.reflection = b[2];
            d.movement = b[4];
            d.anim_left = b[5];
            d.anim_right = b[6];
            d.magnitude = b[8];
            d.strength = b[9];
            d.modifier = b[10];
            d.points = b[11];
            d.bullet = b[12];
            d.bullet_period = b[13];
            d.speed = b[15] + 1;
            d.anim_speed = b[17] + 1;
            d.sound = b[21];
            d.multi_a = b[22];
            d.multi_b = b[23];
            d.piece_size = b[24];
            d.pieces = b[25];
            d.angle = b[26];
            d.anim_lfinish = b[28];
            d.anim_rfinish = b[29];
            d.anim_lshoot = b[30];
            d.anim_rshoot = b[31];
        }
    }
    r.skip_rle();   // the events' names (the editor's)
    {
        Bytes a = r.rle(kAnims << 6);
        for (int i = 0; i < kAnims; ++i) {
            const uint8_t* b = a.data() + (i << 6);
            AnimDef& d = out.anims[size_t(i)];
            d.shoot_x = int8_t(b[0]);
            d.shoot_y = int8_t(b[1]);
            d.accessory = b[2];
            d.acc_x = int8_t(b[3]);
            d.acc_y = int8_t(b[4]);
            d.y_offset = int8_t(b[5]);
            int n = std::min<int>(b[6], 19);
            for (int f = 0; f < n; ++f)
                d.frames.push_back({b[7 + f], int(int8_t(b[26 + f])), int(int8_t(b[45 + f]))});
        }
    }
    r.skip_rle();                // the animations' names
    r.skip(16 * 9 + 9);          // sixteen block names, then 9 unknown bytes
    for (auto& s : out.sounds) s.rate = r.u16();
    for (auto& s : out.sounds) s.name = r.pstr(8);
    out.music = r.pstr(12);
    r.skip(13);
    out.scene = r.pstr(12);
    r.skip(39);
    out.start_x = std::min<int>(r.u16(), kLevelW);
    out.start_y = std::min<int>(r.u16(), kLevelH) + 1;
    out.next_level = r.u8();
    out.next_world = r.u8();
    out.jump_height = (int(r.u16()) - 0xFFFF) / 2;
    r.skip(2);
    out.water_level = r.u16() + 17;
    out.anim_speed = r.u8();
    r.skip(2);
    {
        Bytes p = r.rle(kPlayerAnims * 2);
        for (int i = 0; i < kPlayerAnims; ++i) out.player_anims[size_t(i)] = p[size_t(i << 1)];
    }
    for (auto& m : out.misc_anims) m = r.u8();
    {
        Bytes b = r.rle(kBullets * kBulletLen);
        out.bullets.assign(kBullets, {});
        for (int i = 0; i < kBullets; ++i)
            std::memcpy(out.bullets[size_t(i)].data(), b.data() + i * kBulletLen, kBulletLen);
    }
    r.skip_rle();   // the bullets' names
    out.palette_effect = r.u8();
    int orb = r.u8();
    int orb2 = r.u8();
    out.sky_orb = orb ? orb2 : 0;
    for (auto& s : out.level_sounds) s = r.u8();
    for (auto& a : out.level_anims) a = r.u8();
    if (!r.ok()) return fail("level data cut short");
    return true;
}

// ---- Sprites ---------------------------------------------------------------------

bool decode_sprites(const Bytes& world, const Bytes& mainchar, std::vector<Image>& out) {
    out.clear();
    if (world.size() < 2) return false;
    Reader spec(world), main(mainchar);
    int count = std::min<int>(spec.u16(), 256);
    Bytes xoff = spec.block(size_t(count)), yoff = spec.block(size_t(count));
    if (mainchar.size() >= 2) main.seek(2);
    out.assign(size_t(count), Image{});
    for (int i = 0; i < count; ++i) {
        Image img;
        if (!main.eof()) {
            if (mainchar[main.tell()] == 0xFF) main.skip(2);
            else img = read_sprite(main);
        }
        if (!spec.eof()) {
            if (world[spec.tell()] == 0xFF) spec.skip(2);
            else img = read_sprite(spec);
        }
        img.x_offset = xoff[size_t(i)] << 2;
        img.y_offset = yoff[size_t(i)];
        out[size_t(i)] = std::move(img);
        if (spec.eof()) {
            for (int j = i + 1; j < count; ++j) {
                out[size_t(j)].x_offset = xoff[size_t(j)] << 2;
                out[size_t(j)].y_offset = yoff[size_t(j)];
            }
            break;
        }
    }
    return true;
}

// ---- PLANET ------------------------------------------------------------------------

std::string decode_planet_name(const Bytes& data) {
    if (data.size() < 3) return {};
    Reader r(data);
    r.seek(2);
    size_t n = r.u8();
    return r.str(n);
}

// ---- Fonts -------------------------------------------------------------------------

bool decode_font_0fn(const Bytes& data, Font& out) {
    static const char kId[] = "Digital Dimensions";
    if (data.size() < 21 || std::memcmp(data.data(), kId, 18) != 0 || data[18] != 0x1A) return false;
    Reader r(data);
    r.seek(19);
    out = Font{};
    out.space = r.u8();
    out.line = r.u8();
    out.key = 0;
    while (!r.eof() && out.glyphs.size() < 128) {
        size_t size = r.u16();
        Image g;
        if (size > 4) {
            Bytes px = r.rle(size);
            int w = px[0] | (px[1] << 8), h = px[2] | (px[3] << 8);
            if (w > 0 && h > 0 && size_t(w * h) <= size - 4)
                g = make_image(w, h, Bytes(px.begin() + 4, px.begin() + 4 + w * h), 0);
        }
        out.glyphs.push_back(std::move(g));
    }
    // ASCII to glyph (the original's order: a-z, A-Z, digits, punctuation).
    auto set = [&](int c, int g) { if (g < int(out.glyphs.size())) out.map[size_t(c)] = g; };
    set('!', 107); set('"', 116); set('$', 63); set('\'', 115); set('(', 111); set(')', 112);
    set('+', 105); set(',', 101); set('-', 104); set('.', 102); set('/', 108);
    for (int c = '0'; c <= '9'; ++c) set(c, c + 5);
    set(':', 114); set(';', 113); set('=', 106); set('?', 103);
    for (int c = 'A'; c <= 'Z'; ++c) set(c, c - 38);
    for (int c = 'a'; c <= 'z'; ++c) set(c, c - 96);
    for (auto& m : out.map) if (m >= 0 && out.glyphs[size_t(m)].empty()) m = -1;
    // Some fonts have one case only (FONTMN1: just the "lower case" slots):
    // the other case falls back to it.
    for (int c = 'A'; c <= 'Z'; ++c) {
        int& up = out.map[size_t(c)];
        int& low = out.map[size_t(c + 32)];
        if (up < 0) up = low;
        if (low < 0) low = up;
    }
    return !out.glyphs.empty();
}

bool decode_font_level(const Bytes& data, Font& out) {
    if (data.size() < 2) return false;
    Reader r(data);
    out = Font{};
    int n = std::min<int>(r.u16(), 256);
    for (int i = 0; i < n && !r.eof(); ++i) {
        int w = r.u16() << 2, h = r.u16();
        r.skip(4);
        if (w <= 0 || w > 320 || h <= 0 || h > 200) break;
        Bytes px = unplane(r.block(size_t(w * h)));
        out.glyphs.push_back(make_image(w, h, std::move(px), kSpriteKey));
    }
    out.key = kSpriteKey;
    out.space = 5;
    out.line = out.glyphs.empty() ? 8 : out.glyphs[0].height;
    auto set = [&](int c, int g) { if (g < int(out.glyphs.size())) out.map[size_t(c)] = g; };
    set('%', 36);
    for (int c = '0'; c <= '9'; ++c) set(c, c - 22);
    for (int c = 'A'; c <= 'Z'; ++c) { set(c, c - 65); set(c + 32, c - 65); }
    return !out.glyphs.empty();
}

bool panel_font(const Bytes& px, bool big, Font& out) {
    if (px.size() < size_t(kPanelBytes)) return false;
    out = Font{};
    const int cw = 8, n = big ? 40 : 13, lh = big ? 8 : 7;
    const size_t base = size_t(big ? 40 * 320 : 48 * 320);
    for (int i = 0; i < n; ++i) {
        Bytes g(size_t(cw * lh));
        for (int y = 0; y < lh; ++y)
            std::memcpy(g.data() + y * cw, px.data() + base + size_t(i * cw + y * 320), size_t(cw));
        out.glyphs.push_back(make_image(cw, lh, std::move(g), big ? 31 : -1));
    }
    out.space = 5;
    out.line = lh;
    out.key = big ? 31 : -1;
    auto set = [&](int c, int g) { if (g < n) out.map[size_t(c)] = g; };
    // Big: " 0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ-:."; small: " 0123456789"
    // and the two halves of an infinity sign (written ":;").
    for (int c = '0'; c <= '9'; ++c) set(c, c - 47);
    if (big) {
        for (int c = 'A'; c <= 'Z'; ++c) { set(c, c - 54); set(c + 32, c - 54); }
        set('-', 37); set(':', 38); set('.', 39);
    } else {
        set(':', 11); set(';', 12);
    }
    return true;
}

// ---- PANEL ---------------------------------------------------------------------------

bool decode_panel(const Bytes& data, Panel& out) {
    Reader r(data);
    out = Panel{};
    out.raw = r.rle(kPanelBytes);
    if (!r.ok()) return false;
    out.bar = make_image(320, 32, Bytes(out.raw.begin(), out.raw.begin() + 320 * 32));
    for (int type = 0; type < 6; ++type) {
        Bytes s(64 * 26);
        for (int y = 0; y < 26; ++y)
            for (int x = 0; x < 64; ++x)
                s[size_t(y * 64 + x)] = out.raw[size_t(type * 64 * 32 + y * 64 + (x >> 2) + ((x & 3) << 4) + 55 * 320)];
        out.ammo[size_t(type)] = make_image(64, 26, std::move(s));
    }
    return true;
}

// ---- MENU ------------------------------------------------------------------------------

bool decode_menu(const Bytes& data, Menu& out) {
    Reader r(data);
    out = Menu{};
    // The Holiday Hare release adds a Christmas set in front; this is the
    // ordinary one (the first) in every version.
    out.palette = r.palette();
    out.background = make_image(320, 200, r.rle(320 * 200), 0);
    out.highlight = make_image(320, 200, r.rle(320 * 200), 0);
    if (data.size() > 200000) { r.skip_rle(); r.skip_rle(); r.skip_rle(); }
    out.difficulty_palette = r.palette();
    out.difficulty = make_image(320, 200, r.rle(320 * 200), 0);
    out.episode_palette = r.palette();
    while (!r.eof() && out.episodes.size() < 11) {
        Bytes px = r.rle(134 * 110);
        if (!r.ok()) break;
        out.episodes.push_back(make_image(134, 110, std::move(px)));
    }
    return !out.background.empty();
}

// ---- SOUNDS --------------------------------------------------------------------------

bool decode_sounds(const Bytes& data, std::vector<RawSound>& out) {
    out.clear();
    if (data.size() < 8 || std::memcmp(data.data(), "sfx", 2) != 0 || data[3] != 0x1A) return false;
    Reader r(data);
    r.seek(data.size() - 4);
    size_t header = r.u32();
    if (header >= data.size()) return false;
    size_t n = (data.size() - header) / 18;
    for (size_t i = 0; i < n; ++i) {
        r.seek(header + i * 18);
        RawSound s;
        s.name = r.str(12);
        size_t off = r.u32();
        size_t len = r.u16();
        if (off + len > data.size()) len = off < data.size() ? data.size() - off : 0;
        s.samples.assign(data.begin() + long(off), data.begin() + long(off + len));
        out.push_back(std::move(s));
    }
    return !out.empty();
}

} // namespace jackraubbit
