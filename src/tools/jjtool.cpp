// jackraubbit-tool: looks inside Jazz Jackrabbit's data files.
//
//   jackraubbit-tool info  <data dir>               what each file decodes to
//   jackraubbit-tool level <data dir> <LEVELn.xxx>  a level's header fields
//   jackraubbit-tool dump  <data dir> <out dir>     tilesets, sprites, fonts,
//                                                   menus and level maps as
//                                                   BMP pictures
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "formats/fsx.h"
#include "formats/jazz.h"

using namespace jackraubbit;

namespace {

std::string find_nocase(const std::string& dir, const std::string& name) {
    for (const auto& n : fsx::list(dir)) {
        if (n.size() != name.size()) continue;
        bool same = true;
        for (size_t i = 0; i < n.size() && same; ++i)
            same = std::toupper(static_cast<unsigned char>(n[i])) == std::toupper(static_cast<unsigned char>(name[i]));
        if (same) return fsx::join(dir, n);
    }
    return {};
}

Bytes load(const std::string& dir, const std::string& name) {
    std::string p = find_nocase(dir, name);
    return p.empty() ? Bytes{} : read_file(p);
}

// An 8-bit BMP.
bool write_bmp(const std::string& path, int w, int h, const Bytes& px, const Palette& pal) {
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return false;
    const int stride = (w + 3) & ~3;
    const uint32_t data_off = 14 + 40 + 1024, size = data_off + uint32_t(stride * h);
    auto u16 = [&](uint32_t v) { std::fputc(int(v & 255), f); std::fputc(int((v >> 8) & 255), f); };
    auto u32 = [&](uint32_t v) { u16(v & 0xFFFF); u16(v >> 16); };
    std::fputc('B', f); std::fputc('M', f); u32(size); u32(0); u32(data_off);
    u32(40); u32(uint32_t(w)); u32(uint32_t(h)); u16(1); u16(8); u32(0); u32(uint32_t(stride * h));
    u32(2835); u32(2835); u32(256); u32(0);
    for (int i = 0; i < 256; ++i) {
        std::fputc(pal[size_t(i * 3 + 2)], f); std::fputc(pal[size_t(i * 3 + 1)], f);
        std::fputc(pal[size_t(i * 3)], f); std::fputc(0, f);
    }
    std::vector<uint8_t> row(size_t(stride), 0);
    for (int y = h - 1; y >= 0; --y) {
        std::memcpy(row.data(), px.data() + size_t(y * w), size_t(w));
        std::fwrite(row.data(), 1, row.size(), f);
    }
    std::fclose(f);
    return true;
}

std::string ext_of(const std::string& name) {
    auto d = name.rfind('.');
    return d == std::string::npos ? "" : name.substr(d + 1);
}

int cmd_level(const std::string& dir, const std::string& name) {
    Level lv;
    std::string err;
    if (!decode_level(load(dir, name), lv, &err)) { std::fprintf(stderr, "%s: %s\n", name.c_str(), err.c_str()); return 1; }
    std::printf("%s: level %d world %d, blocks %s, music %s, scene %s\n", name.c_str(), lv.level_num, lv.world_num,
                lv.blocks_ext.c_str(), lv.music.c_str(), lv.scene.c_str());
    std::printf("  start %d,%d  next level %d world %d  jump %d  water %d  anim speed %d  effect %d  orb %d\n",
                lv.start_x, lv.start_y, lv.next_level, lv.next_world, lv.jump_height, lv.water_level,
                lv.anim_speed, lv.palette_effect, lv.sky_orb);
    std::printf("  enemies %d/%d/%d items %d\n  player anims:", lv.enemies_easy, lv.enemies_hard, lv.enemies_turbo, lv.items);
    for (int a : lv.player_anims) std::printf(" %d", a);
    std::printf("\n  misc anims: %d %d %d %d\n  sounds:", lv.misc_anims[0], lv.misc_anims[1], lv.misc_anims[2], lv.misc_anims[3]);
    for (auto& s : lv.sounds) if (!s.name.empty()) std::printf(" %s@%d", s.name.c_str(), s.rate);
    std::printf("\n  level sounds:");
    for (int s : lv.level_sounds) std::printf(" %d", s);
    std::printf("\n  level anims:");
    for (int s : lv.level_anims) std::printf(" %d", s);
    std::printf("\n  events used:");
    std::vector<int> used(128, 0);
    for (auto& c : lv.grid) used[c.event]++;
    for (int i = 1; i < 128; ++i) if (used[size_t(i)]) {
        const auto& e = lv.events[size_t(i)];
        std::printf("\n    %3d x%-3d mod %3d str %2d pts %3d anims %3d/%3d mv %d mag %d", i, used[size_t(i)],
                    e.modifier, e.strength, e.points, e.anim_left, e.anim_right, e.movement, e.magnitude);
    }
    std::printf("\n");
    return 0;
}

int cmd_dump(const std::string& dir, const std::string& out) {
    std::vector<std::string> names = fsx::list(dir);
    int n = 0;
    for (const auto& name : names) {
        std::string up;
        for (char c : name) up += char(std::toupper(static_cast<unsigned char>(c)));
        if (up.rfind("BLOCKS.", 0) == 0) {
            Tileset ts;
            if (!decode_tileset(read_file(fsx::join(dir, name)), ts)) { std::fprintf(stderr, "%s: bad\n", name.c_str()); continue; }
            // 10 tiles a row.
            int rows = (ts.count + 9) / 10;
            Bytes px(size_t(320 * rows * 32), 0);
            for (int t = 0; t < ts.count; ++t)
                for (int y = 0; y < 32; ++y)
                    std::memcpy(px.data() + size_t(((t / 10) * 32 + y) * 320 + (t % 10) * 32),
                                ts.pixels.data() + size_t(t * 1024 + y * 32), 32);
            write_bmp(fsx::join(out, up + ".bmp"), 320, rows * 32, px, ts.palette);
            ++n;
        }
        if (up.rfind("LEVEL", 0) == 0) {
            Level lv;
            if (!decode_level(read_file(fsx::join(dir, name)), lv)) continue;
            std::string bext = lv.blocks_ext == "999" ? std::to_string(lv.world_num) : lv.blocks_ext;
            while (bext.size() < 3) bext = "0" + bext;
            Tileset ts;
            if (!decode_tileset(load(dir, "BLOCKS." + bext), ts)) continue;
            // The whole map at a quarter size.
            const int W = kLevelW * 8, H = kLevelH * 8;
            Bytes px(size_t(W * H), 0);
            for (int ty = 0; ty < kLevelH; ++ty)
                for (int tx = 0; tx < kLevelW; ++tx) {
                    int t = lv.grid[size_t(ty * kLevelW + tx)].tile;
                    if (t >= ts.count) continue;
                    for (int y = 0; y < 8; ++y)
                        for (int x = 0; x < 8; ++x)
                            px[size_t((ty * 8 + y) * W + tx * 8 + x)] = ts.pixels[size_t(t * 1024 + y * 4 * 32 + x * 4)];
                }
            write_bmp(fsx::join(out, up + ".bmp"), W, H, px, ts.palette);
            // The sprite sheet for the level's world.
            std::vector<Image> spr;
            std::string sname = "SPRITES." + std::string(lv.world_num < 10 ? "00" : "0") + std::to_string(lv.world_num);
            if (decode_sprites(load(dir, sname), load(dir, "MAINCHAR.000"), spr)) {
                const int SW = 640;
                int x = 0, y = 0, rowh = 0;
                std::vector<std::array<int, 3>> pos;
                for (auto& s : spr) {
                    if (x + s.width > SW) { x = 0; y += rowh + 2; rowh = 0; }
                    pos.push_back({x, y, 0});
                    x += s.width + 2;
                    rowh = std::max(rowh, s.height);
                }
                int SH = y + rowh + 2;
                Bytes sp(size_t(SW * SH), 0);
                for (size_t i = 0; i < spr.size(); ++i)
                    for (int yy = 0; yy < spr[i].height; ++yy)
                        for (int xx = 0; xx < spr[i].width; ++xx) {
                            uint8_t v = spr[i].pixels[size_t(yy * spr[i].width + xx)];
                            if (v != kSpriteKey) sp[size_t((pos[i][1] + yy) * SW + pos[i][0] + xx)] = v;
                        }
                write_bmp(fsx::join(out, sname + "_" + up + ".bmp"), SW, SH, sp, ts.palette);
            }
            ++n;
        }
        if (up == "MENU.000") {
            Menu m;
            if (!decode_menu(read_file(fsx::join(dir, name)), m)) continue;
            write_bmp(fsx::join(out, "MENU_BG.bmp"), 320, 200, m.background.pixels, m.palette);
            write_bmp(fsx::join(out, "MENU_HI.bmp"), 320, 200, m.highlight.pixels, m.palette);
            write_bmp(fsx::join(out, "MENU_DIFF.bmp"), 320, 200, m.difficulty.pixels, m.difficulty_palette);
            for (size_t i = 0; i < m.episodes.size(); ++i)
                write_bmp(fsx::join(out, "MENU_EP" + std::to_string(i) + ".bmp"), 134, 110, m.episodes[i].pixels, m.episode_palette);
            ++n;
        }
        if (up == "PANEL.000") {
            Panel p;
            if (!decode_panel(read_file(fsx::join(dir, name)), p)) continue;
            Menu m;
            decode_menu(load(dir, "MENU.000"), m);
            Tileset ts;
            decode_tileset(load(dir, "BLOCKS.000"), ts);
            write_bmp(fsx::join(out, "PANEL.bmp"), 320, kPanelBytes / 320, p.raw, ts.palette);
            ++n;
        }
        if (ext_of(up) == "0FN") {
            Font f;
            if (!decode_font_0fn(read_file(fsx::join(dir, name)), f)) { std::fprintf(stderr, "%s: bad font\n", name.c_str()); continue; }
            Menu m;
            decode_menu(load(dir, "MENU.000"), m);
            int W = 320, x = 0, y = 0, rowh = 0;
            std::vector<std::pair<int, int>> pos;
            for (auto& g : f.glyphs) {
                if (x + g.width > W) { x = 0; y += rowh + 1; rowh = 0; }
                pos.push_back({x, y});
                x += g.width + 1;
                rowh = std::max(rowh, g.height);
            }
            int H = y + rowh + 1;
            Bytes px(size_t(W * H), 0);
            for (size_t i = 0; i < f.glyphs.size(); ++i)
                for (int yy = 0; yy < f.glyphs[i].height; ++yy)
                    for (int xx = 0; xx < f.glyphs[i].width; ++xx)
                        px[size_t((pos[i].second + yy) * W + pos[i].first + xx)] = f.glyphs[i].pixels[size_t(yy * f.glyphs[i].width + xx)];
            write_bmp(fsx::join(out, up + ".bmp"), W, H, px, m.difficulty_palette);
            ++n;
        }
    }
    std::printf("%d files dumped to %s\n", n, out.c_str());
    return 0;
}

int cmd_info(const std::string& dir) {
    for (const auto& name : fsx::list(dir)) {
        std::string up;
        for (char c : name) up += char(std::toupper(static_cast<unsigned char>(c)));
        Bytes b = read_file(fsx::join(dir, name));
        if (up.rfind("BLOCKS.", 0) == 0) {
            Tileset ts;
            bool ok = decode_tileset(b, ts); std::printf("%-14s tileset: %s, %d tiles\n", name.c_str(), ok ? "ok" : "BAD", ts.count);
        } else if (up.rfind("LEVEL", 0) == 0) {
            Level lv;
            std::string err;
            bool ok = decode_level(b, lv, &err);
            std::printf("%-14s level: %s %s (level %d world %d, music %s)\n", name.c_str(), ok ? "ok" : "BAD", err.c_str(),
                        lv.level_num, lv.world_num, lv.music.c_str());
        } else if (up.rfind("PLANET.", 0) == 0) {
            std::printf("%-14s planet: %s\n", name.c_str(), decode_planet_name(b).c_str());
        } else if (up == "SOUNDS.000") {
            std::vector<RawSound> s;
            decode_sounds(b, s);
            std::printf("%-14s sounds: %zu:", name.c_str(), s.size());
            for (auto& x : s) std::printf(" %s(%zu)", x.name.c_str(), x.samples.size());
            std::printf("\n");
        } else if (ext_of(up) == "0FN") {
            Font f;
            bool ok = decode_font_0fn(b, f); std::printf("%-14s font: %s, %zu glyphs, space %d line %d\n", name.c_str(), ok ? "ok" : "BAD",
                        f.glyphs.size(), f.space, f.line);
        } else if (up == "FONTS.000") {
            Font f;
            bool ok = decode_font_level(b, f); std::printf("%-14s level font: %s, %zu glyphs\n", name.c_str(), ok ? "ok" : "BAD", f.glyphs.size());
        } else if (up == "MENU.000") {
            Menu m;
            bool ok = decode_menu(b, m); std::printf("%-14s menu: %s, %zu episodes\n", name.c_str(), ok ? "ok" : "BAD", m.episodes.size());
        } else if (up == "PANEL.000") {
            Panel p;
            std::printf("%-14s panel: %s\n", name.c_str(), decode_panel(b, p) ? "ok" : "BAD");
        }
    }
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc >= 3 && !std::strcmp(argv[1], "info")) return cmd_info(argv[2]);
    if (argc >= 4 && !std::strcmp(argv[1], "level")) return cmd_level(argv[2], argv[3]);
    if (argc >= 4 && !std::strcmp(argv[1], "dump")) return cmd_dump(argv[2], argv[3]);
    std::fprintf(stderr, "usage: jackraubbit-tool info|level|dump <data dir> [...]\n");
    return 1;
}
