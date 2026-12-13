// Format tests. The plain run uses synthetic data only (CI has no game data);
// `--data <dir>` also checks the decoders against a real Jazz Jackrabbit.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include "formats/datadir.h"
#include "formats/jazz.h"
#include "formats/scene.h"
#include "music.h"
#include "xex_header.h"

using namespace jackraubbit;

static int g_fail = 0;
#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #c); ++g_fail; } } while (0)

static void put16(Bytes& b, int v) { b.push_back(uint8_t(v)); b.push_back(uint8_t(unsigned(v) >> 8)); }
static void put32(Bytes& b, uint32_t v) { for (int i = 0; i < 4; ++i) b.push_back(uint8_t(v >> (8 * i))); }

// An RLE block as the original's tools wrote them: runs of 3+ as repeats,
// the rest as copies, the last byte behind a 0 code.
static Bytes rle_block(const Bytes& raw) {
    Bytes codes;
    size_t i = 0;
    const size_t n = raw.size();
    if (!n) { Bytes b; put16(b, 0); return b; }
    while (i + 1 < n) {
        size_t run = 1;
        while (i + run < n - 1 && raw[i + run] == raw[i] && run < 127) ++run;
        if (run >= 3) {
            codes.push_back(uint8_t(0x80 | run));
            codes.push_back(raw[i]);
            i += run;
            continue;
        }
        size_t lit = 0;
        while (i + lit < n - 1 && lit < 127) {
            if (i + lit + 2 < n - 1 && raw[i + lit] == raw[i + lit + 1] && raw[i + lit] == raw[i + lit + 2]) break;
            ++lit;
        }
        codes.push_back(uint8_t(lit));
        codes.insert(codes.end(), raw.begin() + long(i), raw.begin() + long(i + lit));
        i += lit;
    }
    codes.push_back(0);
    codes.push_back(raw[n - 1]);
    Bytes b;
    put16(b, int(codes.size()));
    b.insert(b.end(), codes.begin(), codes.end());
    return b;
}

static void test_rle() {
    Bytes raw;
    for (int i = 0; i < 300; ++i) raw.push_back(uint8_t(i < 100 ? 7 : i % 13));
    Bytes blk = rle_block(raw);
    Reader r(blk);
    Bytes out = r.rle(raw.size());
    CHECK(out == raw);
    CHECK(r.tell() == blk.size());
    CHECK(r.ok());
    // A block that runs short is zero-filled; one that claims more bytes
    // than the file has is flagged.
    Bytes short_blk = {3, 0, 0x82, 9, 0};
    Reader r2(short_blk);
    Bytes s = r2.rle(4);
    CHECK(s.size() == 4 && s[0] == 9 && s[1] == 9);
    Bytes bad = {200, 0, 1};
    Reader r3(bad);
    r3.rle(10);
    CHECK(!r3.ok());
}

static void test_palette_planes() {
    uint8_t six[768];
    for (int i = 0; i < 768; ++i) six[i] = uint8_t(i % 64);
    Palette p = vga_palette(six);
    CHECK(p[0] == 0 && p[63] == 255 && p[32] == 130);
    // Plane order: bytes 0..3 of the block are pixels 0, 4, 8, 12.
    Bytes planar(16);
    for (int i = 0; i < 16; ++i) planar[size_t(i)] = uint8_t(i);
    Bytes lin = unplane(planar);
    CHECK(lin[0] == 0 && lin[1] == 4 && lin[2] == 8 && lin[3] == 12 && lin[4] == 1 && lin[15] == 15);
}

static Bytes planed(const Bytes& linear) {
    Bytes p(linear.size());
    const size_t q = linear.size() / 4;
    for (size_t i = 0; i < linear.size(); ++i) p[(i >> 2) + (i & 3) * q] = linear[i];
    return p;
}

static void test_tileset() {
    Bytes f;
    Bytes pal(768, 10);
    auto b = rle_block(pal);
    f.insert(f.end(), b.begin(), b.end());   // palette
    f.insert(f.end(), b.begin(), b.end());   // sky
    f.insert(f.end(), b.begin(), b.end());   // second sky
    f.push_back('o'); f.push_back('k');
    for (int t = 0; t < 60; ++t) {
        Bytes tile(1024, uint8_t(t));
        tile[5] = 99;
        auto tb = rle_block(tile);
        f.insert(f.end(), tb.begin(), tb.end());
    }
    f.push_back(' '); f.push_back(' ');
    Tileset ts;
    CHECK(decode_tileset(f, ts));
    CHECK(ts.count == 60);
    CHECK(ts.pixels.size() == 60 * 1024);
    CHECK(ts.pixels[59 * 1024] == 59 && ts.pixels[59 * 1024 + 5] == 99);
    CHECK(ts.palette[0] == ((10 << 2) | (10 >> 4)));
}

static void test_sprites() {
    // SPRITES: two sprites, the first a placeholder (MAINCHAR's is used),
    // the second an unmasked 8x2 sprite. MAINCHAR: two bytes, then sprite 0.
    // MAINCHAR's sprite 0: a plain 4x1, pixels 1 2 3 4.
    Bytes main = {0, 0};
    put16(main, 1); put16(main, 1); put16(main, 0); put16(main, 0); put16(main, 0);
    Bytes px = planed({1, 2, 3, 4});
    main.insert(main.end(), px.begin(), px.end());
    main.push_back(0xFF); main.push_back(0);   // sprite 1: none in MAINCHAR

    Bytes spec;
    put16(spec, 2);
    spec.push_back(1); spec.push_back(2);      // x offsets (<< 2)
    spec.push_back(5); spec.push_back(6);      // y offsets
    spec.push_back(0xFF); spec.push_back(0);   // sprite 0: MAINCHAR's
    put16(spec, 2); put16(spec, 2); put16(spec, 0); put16(spec, 0); put16(spec, 0);
    Bytes lin;
    for (int i = 0; i < 16; ++i) lin.push_back(uint8_t(20 + i));
    Bytes p2 = planed(lin);
    spec.insert(spec.end(), p2.begin(), p2.end());

    std::vector<Image> out;
    CHECK(decode_sprites(spec, main, out));
    CHECK(out.size() == 2);
    if (out.size() == 2) {
        CHECK(out[0].width == 4 && out[0].height == 1);
        CHECK(out[0].pixels.size() == 4 && out[0].pixels[0] == 1 && out[0].pixels[3] == 4);
        CHECK(out[0].x_offset == 4 && out[0].y_offset == 5);
        CHECK(out[1].width == 8 && out[1].height == 2 && out[1].pixels[9] == 29);
        CHECK(out[1].x_offset == 8 && out[1].y_offset == 6);
    }
}

static void test_font_sounds() {
    Bytes f(reinterpret_cast<const uint8_t*>("Digital Dimensions"), reinterpret_cast<const uint8_t*>("Digital Dimensions") + 18);
    f.push_back(0x1A);
    f.push_back(6); f.push_back(9);          // space, line
    // glyph 0: empty; glyph 1 ('a'): 2x2
    put16(f, 0);
    Bytes g = {2, 0, 2, 0, 1, 2, 3, 4};
    Bytes gb = rle_block(g);
    put16(f, int(g.size()));
    f.insert(f.end(), gb.begin(), gb.end());
    Font font;
    CHECK(decode_font_0fn(f, font));
    CHECK(font.glyphs.size() == 2);
    CHECK(font.map['a'] == 1 && font.map['b'] == -1 && font.space == 6 && font.line == 9);
    if (font.glyphs.size() == 2) CHECK(font.glyphs[1].width == 2 && font.glyphs[1].pixels[3] == 4);

    Bytes s = {'s', 'f', 'x', 0x1A};
    size_t data_at = s.size();
    s.push_back(0x10); s.push_back(0xF0); s.push_back(0x7F);
    size_t header = s.size();
    const char name[12] = "BOOM";
    s.insert(s.end(), name, name + 12);
    put32(s, uint32_t(data_at));
    put16(s, 3);
    put32(s, uint32_t(header));
    std::vector<RawSound> snd;
    CHECK(decode_sounds(s, snd));
    CHECK(snd.size() == 1 && snd[0].name == "BOOM" && snd[0].samples.size() == 3 && snd[0].samples[1] == 0xF0);
}

static void test_level_header() {
    Bytes junk(40, 0);
    Level lv;
    std::string err;
    CHECK(!decode_level(junk, lv, &err));
    CHECK(!err.empty());
}

static void test_scene_garbage() {
    Scene s;
    CHECK(!decode_scene(Bytes(10, 0), s));
    // A compacted frame: fill 2 columns with colour 7, skip, raw column.
    SceneFrame f{']' | ('[' << 8), {0x41, 7, 0x80, 0x00, 9}, 0};
    Bytes px(size_t(kSceneW) * kSceneH, 0);
    apply_scene_frame(f, px.data());
    CHECK(px[0] == 7 && px[1] == 7 && px[2] == 0 && px[3] == 9 && px[size_t(kSceneW) * 199 + 3] == 9);
}

static void test_music_rejects_garbage() {
    ModMusic m;
    std::vector<uint8_t> junk(64, 0x55);
    CHECK(!m.play(junk, 44100, true));
    CHECK(!m.playing());
}

// The .xex header's title ID (platform/xenon/xex_header.h), as Quit's "back"
// reads it on the Xbox 360.
static void test_xex_header() {
    std::vector<unsigned char> h(0x200, 0);
    auto be = [&](size_t at, uint32_t v) { for (int i = 0; i < 4; ++i) h[at + size_t(i)] = uint8_t(v >> (24 - 8 * i)); };
    std::memcpy(h.data(), "XEX2", 4);
    be(0x14, 2);
    be(0x18, 0x00010100); be(0x1C, 0x1234);
    be(0x20, XEX_EXECUTION_INFO_KEY); be(0x24, 0x100);
    be(0x100 + 12, 0x4A415A5A);
    CHECK(xex_title_id(h.data(), h.size()) == 0x4A415A5Au);
    CHECK(xex_is_startable(h.data(), h.size()));
    h[0] = 'Y';
    CHECK(xex_title_id(h.data(), h.size()) == 0);
}

// Against the player's own files (shareware 1.0 or registered).
static void test_real_data(const std::string& dir) {
    DataDir d;
    CHECK(d.open(dir));
    CHECK(DataDir::missing(dir).empty());
    Tileset ts;
    CHECK(decode_tileset(d.read("BLOCKS.000"), ts));
    CHECK(ts.count >= 60 && ts.count <= 240 && ts.count % 60 == 0);
    Level lv;
    std::string err;
    CHECK(decode_level(d.read("LEVEL0.000"), lv, &err));
    CHECK(lv.level_num == 0 && lv.world_num == 0);
    CHECK(lv.music.size() > 4 && lv.start_x < kLevelW && lv.start_y < kLevelH);
    // Every map tile is one the tileset has.
    int bad = 0;
    for (const auto& c : lv.grid) if (c.tile >= ts.count) ++bad;
    CHECK(bad == 0);
    // Every player animation has frames.
    for (int a : lv.player_anims) CHECK(!lv.anims[size_t(a)].frames.empty());
    std::vector<Image> spr;
    CHECK(decode_sprites(d.read("SPRITES.000"), d.read("MAINCHAR.000"), spr));
    CHECK(spr.size() > 100);
    int drawn = 0;
    for (const auto& s : spr) if (!s.empty()) ++drawn;
    CHECK(drawn > 100);
    CHECK(!decode_planet_name(d.read("PLANET.000")).empty());
    Menu m;
    CHECK(decode_menu(d.read("MENU.000"), m));
    CHECK(!m.episodes.empty());
    Panel p;
    CHECK(decode_panel(d.read("PANEL.000"), p));
    std::vector<RawSound> snd;
    CHECK(decode_sounds(d.read("SOUNDS.000"), snd));
    CHECK(snd.size() > 10);
    for (const char* fn : {"FONTMN1.0FN", "FONTMN2.0FN", "FONTBIG.0FN", "FONTINY.0FN", "FONT2.0FN"}) {
        Font f;
        CHECK(decode_font_0fn(d.read(fn), f));
        CHECK(f.map['A'] >= 0);
    }
    Font lf;
    CHECK(decode_font_level(d.read("FONTS.000"), lf));
    // Cutscenes: STARTUP.0SC's intro animation, and every scene decodes.
    Scene sc;
    std::string serr;
    CHECK(decode_scene(d.read("STARTUP.0SC"), sc, &serr));
    CHECK(!sc.pages.empty() && !sc.anims.empty());
    for (const auto& [id, a] : sc.anims) {
        CHECK(a.has_background && !a.frames.empty());
        Bytes px = a.background;
        for (const auto& f : a.frames) apply_scene_frame(f, px.data());
    }
    for (const auto& n : d.names()) {
        if (n.size() > 4 && (n.substr(n.size() - 4) == ".0SC" || n.substr(n.size() - 4) == ".0sc")) {
            Scene s2;
            CHECK(decode_scene(d.read(n), s2));
        }
    }
    Planet pl;
    CHECK(decode_planet(d.read("PLANET.000"), pl));
    CHECK(!pl.name.empty() && pl.image.pixels.size() == 64 * 55);
    // The menu song plays and makes sound.
    ModMusic mus;
    Bytes song = d.read("MENUSNG.PSM");
    CHECK(mus.play(song, 44100, true));
    std::vector<float> out(size_t(44100) * 2, 0.0f);
    for (int i = 0; i < 10; ++i) mus.render(out.data(), 4410, 1.0f);
    float peak = 0;
    for (float v : out) peak = std::max(peak, std::fabs(v));
    CHECK(peak > 0.01f);
}

int main(int argc, char** argv) {
    test_rle();
    test_palette_planes();
    test_tileset();
    test_sprites();
    test_font_sounds();
    test_level_header();
    test_scene_garbage();
    test_music_rejects_garbage();
    test_xex_header();
    if (argc >= 3 && std::strcmp(argv[1], "--data") == 0) test_real_data(argv[2]);
    if (g_fail) { std::fprintf(stderr, "%d check(s) failed\n", g_fail); return 1; }
    std::printf("all format tests passed\n");
    return 0;
}
