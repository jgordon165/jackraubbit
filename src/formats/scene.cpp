#include "formats/scene.h"

#include <algorithm>
#include <cstring>

namespace jackraubbit {

namespace {

constexpr int hdr(char a, char b) { return (uint8_t(a)) | (uint8_t(b) << 8); }
constexpr int kAni = hdr('A', 'N'), k11 = hdr('1', '1'), k1L = hdr('1', 'L'), k00 = 0,
              kFF = hdr('F', 'F'), kRN = hdr('R', 'N'), kRB = hdr('R', 'B'), kRC = hdr('R', 'C'),
              kRL = hdr('R', 'L'), kRR = hdr('R', 'R'), kEnd = hdr('_', 'E'), kCompacted = hdr(']', '['),
              kMX = hdr('M', 'X'), kST = hdr('S', 'T'), kSL = hdr('S', 'L'), kPL = hdr('P', 'L');

uint16_t rd16(const uint8_t*& p, const uint8_t* end) {
    if (p + 2 > end) { p = end; return 0; }
    uint16_t v = uint16_t(p[0] | (p[1] << 8));
    p += 2;
    return v;
}

// A full frame: alternating runs of skipped and drawn pixels.
void full_frame(const Bytes& d, uint8_t* px) {
    const uint8_t* p = d.data();
    const uint8_t* end = p + d.size();
    size_t pos = 0;
    const size_t N = size_t(kSceneW) * kSceneH;
    bool trans = true;
    while (p < end && pos < N) {
        uint8_t h = *p++;
        size_t fill = 0;
        if ((h & 0x7F) == 0x7F) {
            fill = rd16(p, end);
            if (trans) fill += 255;
        } else if (h) {
            if (trans) {
                fill = h;
            } else {
                fill = h & 0x1F;
                switch (h & 0x60) {
                case 0x00: {
                    size_t k = std::min({fill, N - pos, size_t(end - p)});
                    std::memcpy(px + pos, p, k);
                    p += fill;
                    break;
                }
                case 0x20:
                    if (pos >= size_t(kSceneW))
                        for (size_t i = 0; i < fill && pos + i < N; ++i) px[pos + i] = px[pos + i - kSceneW];
                    break;
                case 0x60:
                    fill = h & 0x3F;
                    [[fallthrough]];
                case 0x40:
                    if (p < end) {
                        std::memset(px + pos, *p, std::min(fill, N - pos));
                        ++p;
                    }
                    break;
                }
            }
        } else {
            return;
        }
        pos += fill;
        if (h & 0x80) trans = false; else trans = !trans;
    }
}

// A compacted frame: runs of columns (each filled to the bottom).
void compacted(const Bytes& d, uint8_t* px) {
    const uint8_t* p = d.data();
    const uint8_t* end = p + d.size();
    const size_t N = size_t(kSceneW) * kSceneH;
    size_t pos = 0;
    auto fill_columns = [&](uint8_t c, size_t cols) {
        size_t s = pos;
        while (s + cols <= N) { std::memset(px + s, c, cols); s += kSceneW; }
        if (s < N) std::memset(px + s, c, N - s);
    };
    while (p < end && pos < N) {
        uint8_t h = *p++;
        size_t w;
        if (h == 0x7F) {
            w = rd16(p, end);
            uint8_t c = p < end ? *p++ : 0;
            fill_columns(c, w);
        } else if (h == 0xFF) {
            w = rd16(p, end);
        } else if (h & 0x80) {
            w = size_t(h - 0x80) + 1;
        } else if (h & 0x40) {
            uint8_t c = p < end ? *p++ : 0;
            w = size_t(h - 0x40) + 1;
            fill_columns(c, w);
        } else {
            w = size_t(h & 0x3F) + 1;
            for (size_t col = 0; col < w && p < end; ++col) {
                uint8_t c = *p++;
                if (c != 0xFF)
                    for (size_t s = pos + col; s < N; s += kSceneW) px[s] = c;
            }
        }
        pos += w;
    }
}

// RLE without a size in front (the scenes' images 5..7).
Bytes unrle_plain(const uint8_t* d, size_t n, size_t out_n) {
    Bytes out(out_n, 0);
    size_t i = 0, o = 0;
    while (i < n && o < out_n) {
        uint8_t code = d[i];
        size_t amount = code & 127;
        if (code & 128) {
            if (i + 1 >= n) break;
            size_t k = std::min(amount, out_n - o);
            std::memset(out.data() + o, d[i + 1], k);
            i += 2; o += k;
        } else if (amount) {
            size_t k = std::min({amount, out_n - o, n - i - 1});
            std::memcpy(out.data() + o, d + i + 1, k);
            i += amount + 1; o += k;
        } else {
            if (i + 1 < n) out[o++] = d[i + 1];
            break;
        }
    }
    return out;
}

size_t data_left(const Reader& r) { return r.size() - std::min(r.tell(), r.size()); }

void load_ani(Reader& r, SceneAnim& a, int id, Scene& sc) {
    r.u16();   // data length
    r.u16();   // frames
    int type = 0;
    for (int guard = 0; type != kPL && guard < 64 && r.ok() && !r.eof(); ++guard) {
        type = r.u16();
        if (type == kSL) {
            r.u16();
            int n = r.u8();
            for (int i = 0; i < n; ++i) a.sounds.push_back(r.lstr());
        } else if (type == kPL) {
            r.u16();   // length
            sc.palettes[id] = r.palette(true);
            for (int guard2 = 0; guard2 < 100000 && r.ok(); ++guard2) {
                int value = r.u16();
                size_t size = r.u16();
                size_t next = r.tell() + size;
                bool more = true;
                if (value == kEnd) {
                    more = false;
                } else if (value == k11) {
                    // RLE codes with no size in front.
                    Bytes raw = r.block(std::min(size, data_left(r)));
                    a.background = unrle(raw.data(), raw.size(), size_t(kSceneW) * kSceneH);
                    a.has_background = true;
                } else if (value == k1L) {
                    Bytes px(size_t(kSceneW) * kSceneH, 0);
                    compacted(r.block(size), px.data());
                    a.background = std::move(px);
                    a.has_background = true;
                } else if (value == kFF || value == kRC || value == kCompacted) {
                    a.frames.push_back({value, r.block(size), 0});
                } else if (value == kRN || value == kRB || value == kRL || value == kMX) {
                    // unsupported frame kinds
                } else if (value == kRR) {
                    a.reverse = true;
                } else if (value == kST) {
                    int se = r.u8();
                    r.u8(); r.u8();
                    if (!a.frames.empty()) a.frames.back().sound = se;
                } else if (value == k00) {
                    // Padding: zero longs to skip.
                    uint32_t lv = r.u32();
                    while (lv == 0 && r.ok() && !r.eof()) { lv = r.u32(); next += 4; }
                } else {
                    more = false;
                }
                r.seek(next);
                if (!more) break;
            }
        }
    }
}

}  // namespace

void apply_scene_frame(const SceneFrame& f, uint8_t* pixels) {
    if (f.type == kCompacted) compacted(f.data, pixels);
    else if (f.type == kFF) full_frame(f.data, pixels);
}

bool decode_scene(const Bytes& data, Scene& out, std::string* err) {
    auto fail = [&](const char* m) { if (err) *err = m; return false; };
    static const char kId[] = "Digital Dimensions";
    if (data.size() < 25 || std::memcmp(data.data(), kId, 18) != 0 || data[18] != 0x1A) return fail("not a scene");
    out = Scene{};
    Reader r(data);
    r.seek(19);
    size_t data_offset = r.u32();
    int script_items = r.u16();
    std::vector<size_t> scripts(static_cast<size_t>(script_items));
    for (auto& s : scripts) s = r.u32();
    r.seek(data_offset);
    int data_items = r.u16() + 1;
    std::vector<size_t> offsets(size_t(std::max(0, data_items)));
    for (auto& o : offsets) o = r.u32();
    if (!r.ok()) return fail("scene header cut short");

    for (int i = 0; i < data_items; ++i) {
        r.seek(offsets[size_t(i)]);
        size_t len = r.u16();
        if (int(len) == kAni) {
            SceneAnim a;
            load_ani(r, a, i, out);
            out.anims[i] = std::move(a);
            continue;
        }
        int type = r.u8();
        if (type >= 3 && type <= 7) {
            int w = std::min<int>(r.u16(), kSceneW);
            int h = type == 3 ? r.u8() : std::min<int>(r.u16(), kSceneH);
            Image im;
            im.width = w; im.height = h; im.key = -1;   // drawn opaque
            if (type >= 5) {
                r.seek(r.tell() - 5);
                Bytes raw = r.block(len);
                Bytes px = unrle_plain(raw.data(), raw.size(), size_t(w * h + 4));
                im.pixels.assign(px.begin() + 4, px.end());
            } else {
                // RLE codes with no size in front.
                size_t at = r.tell();
                im.pixels = unrle(data.data() + at, data.size() - at, size_t(w * h));
            }
            im.pixels.resize(size_t(w * h), 0);
            out.images[i] = std::move(im);
        } else {
            // A palette: its RLE codes start right after the length.
            r.seek(r.tell() - 3);
            out.palettes[i] = r.palette();
        }
    }

    const size_t script_end = offsets.empty() ? data.size() : offsets[0];
    int align = 0, font = 0, shadow = -1, colour = 0;
    for (int pi = 0; pi < script_items; ++pi) {
        ScenePage pg;
        r.seek(scripts[size_t(pi)]);
        if (r.u8() != 0x50) { out.pages.push_back(pg); continue; }
        r.u16();
        pg.palette = r.u16();
        int tx = -1, ty = -1, extra = -1;
        int rx = -1, ry = 0, rw = 0, rh = 0;
        bool rect_valid = false;
        bool done = false;
        while (!done && r.tell() < script_end && r.ok()) {
            int t = r.u8();
            switch (t) {
            case 0x23: pg.yes_no = true; break;
            case 0x2D: pg.stop_music = true; break;
            case 0xA6: pg.anim_loops = int(r.u32()); pg.anim_speed = r.u16(); pg.anim = r.u16(); break;
            case 0xA7: pg.next_after_anim = r.u8(); break;
            case 0x3F: pg.transition = r.u8(); break;
            case 0x4C: { int x = r.s16(), y = r.s16(), id = r.u16(); pg.backgrounds.push_back({x, y, id}); break; }
            case 0x2A: pg.music = r.lstr(); break;
            case 0x51: if (r.u8() == 0x2D) pg.stop_music = true; break;
            case 0x57: rx = r.s16(); ry = r.s16(); rw = r.s16() - rx; rh = r.s16() - ry; rect_valid = true; break;
            case 0x58: { int id = r.u16(); out.fonts[id] = r.lstr(); break; }
            case 0x47: tx = r.s16(); ty = r.s16(); break;
            case 0x41: colour = r.u16(); break;
            case 0x45: r.u16(); break;
            case 0x46: font = r.u16(); break;
            case 0x5F: extra = r.s16(); break;
            case 0xB1: pg.fade = r.u16(); break;
            case 0xDB: { int on = r.u8(); int c = r.u8(); shadow = on ? c : -1; break; }
            case 0x4A: align = r.u8(); break;
            case 0x4B: case 0xD9: r.u8(); r.u16(); break;
            case 0x5E: case 0x40: {
                SceneText st;
                size_t n = r.u8();
                st.text = r.block(n);
                if (t == 0x5E) {
                    // Page numbers in the text: "page n of m".
                    for (size_t k = 1; k < st.text.size(); ++k) {
                        uint8_t& c = st.text[k];
                        if (c == 0x8B) {
                            if (pi >= 9) st.text[k - 1] = uint8_t((pi + 1) / 10 + 53);
                            c = uint8_t((pi + 1) % 10 + 53);
                        } else if (c == 0x8A) {
                            if (script_items >= 10) st.text[k - 1] = uint8_t(script_items / 10 + 53);
                            c = uint8_t(script_items % 10 + 53);
                        } else if (c == 0x8C) {
                            if (k >= 2) st.text[k - 2] = '0';
                            st.text[k - 1] = '0';
                            c = '0';
                        } else if (c > 0x8C) {
                            c = '0';
                        }
                    }
                }
                st.alignment = align; st.font = font; st.colour = colour; st.shadow = shadow;
                if (tx != -1) { st.x = tx; st.y = ty; tx = ty = -1; }
                if (rect_valid) { st.rect_x = rx; st.rect_y = ry; st.rect_w = rw; st.rect_h = rh; rect_valid = false; }
                if (extra != -1) { st.extra_line = extra; extra = -1; }
                pg.texts.push_back(std::move(st));
                break;
            }
            case 0x5D: pg.time = r.u16() & 255; break;
            case 0x50: case 0x3E: r.u8(); done = true; break;
            default: done = true; break;
            }
        }
        out.pages.push_back(std::move(pg));
    }
    return !out.pages.empty();
}

bool decode_planet(const Bytes& data, Planet& out) {
    if (data.size() < 8) return false;
    Reader r(data);
    out = Planet{};
    out.id = r.u16();
    out.name = r.lstr();
    out.palette = r.palette(true);
    out.image.width = 64;
    out.image.height = 55;
    out.image.key = 0;
    out.image.pixels = r.block(64 * 55);
    return r.ok();
}

} // namespace jackraubbit
