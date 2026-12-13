#include "video.h"
#include "builtin_font.h"

#include <algorithm>

namespace jackraubbit {

void Screen::rect(int x, int y, int w, int h, uint8_t c) {
    int x0 = std::max(x, clip.x0), y0 = std::max(y, clip.y0);
    int x1 = std::min(x + w, clip.x1), y1 = std::min(y + h, clip.y1);
    for (int yy = y0; yy < y1; ++yy)
        std::fill(px.begin() + yy * kScreenW + x0, px.begin() + yy * kScreenW + std::max(x0, x1), c);
}

void Screen::pixel(int x, int y, uint8_t c) {
    if (x >= clip.x0 && x < clip.x1 && y >= clip.y0 && y < clip.y1) px[size_t(y * kScreenW + x)] = c;
}

void Screen::image(const Image& im, int x, int y, int flip, int remap, const uint8_t* lut) {
    if (im.empty()) return;
    const int w = im.width, h = im.height, key = im.key;
    const int sx0 = std::max(0, clip.x0 - x), sx1 = std::min(w, clip.x1 - x);
    const int sy0 = std::max(0, clip.y0 - y), sy1 = std::min(h, clip.y1 - y);
    if (sx1 <= sx0 || sy1 <= sy0) return;
    for (int sy = sy0; sy < sy1; ++sy) {
        const int ry = (flip & 2) ? h - 1 - sy : sy;
        const uint8_t* row = im.pixels.data() + size_t(ry * w);
        uint8_t* dst = px.data() + size_t((y + sy) * kScreenW + x);
        for (int sx = sx0; sx < sx1; ++sx) {
            uint8_t v = row[(flip & 1) ? w - 1 - sx : sx];
            if (int(v) == key) continue;
            dst[sx] = remap >= 0 ? uint8_t(remap) : lut ? lut[v] : v;
        }
    }
}

void Screen::tile(const uint8_t* t, int x, int y, bool opaque) {
    const int sx0 = std::max(0, clip.x0 - x), sx1 = std::min(kTile, clip.x1 - x);
    const int sy0 = std::max(0, clip.y0 - y), sy1 = std::min(kTile, clip.y1 - y);
    if (sx1 <= sx0 || sy1 <= sy0) return;
    for (int sy = sy0; sy < sy1; ++sy) {
        const uint8_t* row = t + sy * kTile;
        uint8_t* dst = px.data() + size_t((y + sy) * kScreenW + x);
        if (opaque) { std::copy(row + sx0, row + sx1, dst + sx0); continue; }
        for (int sx = sx0; sx < sx1; ++sx)
            if (row[sx] != kTileKey) dst[sx] = row[sx];
    }
}

int Screen::text(const Font& f, const std::string& s, int x, int y, int remap, const uint8_t* lut) {
    int x0 = x;
    for (unsigned char c : s) {
        int g = c < 128 ? f.map[c] : -1;
        if (g < 0) { x += f.space; continue; }
        const Image& im = f.glyphs[size_t(g)];
        image(im, x, y, 0, remap, lut);
        x += im.width;
    }
    return x - x0;
}

void Screen::build_shades() {
    static const float kScale[5] = {0.45f, 0.70f, 1.0f, 1.30f, 1.65f};
    for (int l = 0; l < 5; ++l) {
        for (int i = 0; i < 256; ++i) {
            float r = pal[size_t(i * 3)] * kScale[l], g = pal[size_t(i * 3 + 1)] * kScale[l], b = pal[size_t(i * 3 + 2)] * kScale[l];
            if (l > 2) { r += 12 * (l - 2); g += 12 * (l - 2); b += 12 * (l - 2); }
            int best = i;
            float bd = 1e30f;
            for (int j = 0; j < 256; ++j) {
                float dr = pal[size_t(j * 3)] - r, dg = pal[size_t(j * 3 + 1)] - g, db = pal[size_t(j * 3 + 2)] - b;
                float dist = dr * dr + dg * dg + db * db;
                if (dist < bd) { bd = dist; best = j; }
            }
            shades_[size_t(l)][size_t(i)] = uint8_t(best);
        }
    }
    shade_valid_ = true;
}

void Screen::shade(int x, int y, int w, int h, int level) {
    if (!shade_valid_) build_shades();
    const auto& lut = shades_[size_t(std::clamp(level, -2, 2) + 2)];
    int x0 = std::max(x, clip.x0), y0 = std::max(y, clip.y0);
    int x1 = std::min(x + w, clip.x1), y1 = std::min(y + h, clip.y1);
    for (int yy = y0; yy < y1; ++yy)
        for (int xx = x0; xx < x1; ++xx) {
            uint8_t& p = px[size_t(yy * kScreenW + xx)];
            p = lut[p];
        }
}

int Screen::text_width(const Font& f, const std::string& s) {
    int w = 0;
    for (unsigned char c : s) {
        int g = c < 128 ? f.map[c] : -1;
        w += g < 0 ? f.space : f.glyphs[size_t(g)].width;
    }
    return w;
}

bool Window::open(const char* title, int scale, bool fullscreen, bool headless) {
    headless_ = headless;
    if (headless) return true;
    // VGA mode 13h was shown on a 4:3 monitor: 320x200 pixels stretched to
    // 320x240 shape.
    Uint32 flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI;
    if (fullscreen) flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;
    win_ = SDL_CreateWindow(title, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                            kScreenW * scale, 240 * scale, flags);
    if (!win_) return false;
    ren_ = SDL_CreateRenderer(win_, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!ren_) ren_ = SDL_CreateRenderer(win_, -1, SDL_RENDERER_SOFTWARE);
    if (!ren_) return false;
    tex_ = SDL_CreateTexture(ren_, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, kScreenW, kScreenH);
    return tex_ != nullptr;
}

void Window::close() {
    if (tex_) SDL_DestroyTexture(tex_);
    if (ren_) SDL_DestroyRenderer(ren_);
    if (win_) SDL_DestroyWindow(win_);
    tex_ = nullptr; ren_ = nullptr; win_ = nullptr;
}

void Window::toggle_fullscreen() {
    if (!win_) return;
    bool fs = SDL_GetWindowFlags(win_) & SDL_WINDOW_FULLSCREEN_DESKTOP;
    SDL_SetWindowFullscreen(win_, fs ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
}

void Window::present(const Screen& s) {
    if (headless_ || !tex_) return;
    std::array<uint32_t, 256> lut;
    int f = int(std::clamp(s.fade, 0.0f, 1.0f) * 256.0f);
    // Flash: every colour part-way to white (the level start's white-in,
    // TNT, being hurt).
    const int fl = int(std::clamp(s.flash, 0.0f, 1.0f) * 256.0f);
    const int white[3] = {255, 255, 255};
    for (int i = 0; i < 256; ++i) {
        int c[3];
        for (int k = 0; k < 3; ++k) {
            int v = s.pal[size_t(i * 3 + k)];
            c[k] = (v + ((white[k] - v) * fl >> 8)) * f >> 8;
        }
        uint32_t r = uint32_t(c[0]), g = uint32_t(c[1]), b = uint32_t(c[2]);
        lut[size_t(i)] = 0xFF000000u | r << 16 | g << 8 | b;
    }
    // Converted into our own buffer, then one SDL_UpdateTexture: the path
    // every renderer handles alike (the Xbox 360's GPU renderer uploads whole
    // rows straight from it; a lock goes through a shadow copy read back
    // from the GPU).
    frame_.resize(size_t(kScreenW) * kScreenH);
    for (size_t i = 0; i < frame_.size(); ++i) frame_[i] = lut[s.px[i]];
    SDL_UpdateTexture(tex_, nullptr, frame_.data(), kScreenW * 4);
    int ow, oh;
    SDL_GetRendererOutputSize(ren_, &ow, &oh);
    // Largest 4:3 rectangle that fits.
    int w = ow, h = ow * 3 / 4;
    if (h > oh) { h = oh; w = oh * 4 / 3; }
    dst_ = {(ow - w) / 2, (oh - h) / 2, w, h};
    SDL_SetRenderDrawColor(ren_, 0, 0, 0, 255);
    SDL_RenderClear(ren_);
    SDL_RenderCopy(ren_, tex_, nullptr, &dst_);
    SDL_RenderPresent(ren_);
}

void Window::to_screen(int wx, int wy, int& sx, int& sy) const {
    int ww = 1, wh = 1, ow = 1, oh = 1;
    if (win_) { SDL_GetWindowSize(win_, &ww, &wh); SDL_GetRendererOutputSize(ren_, &ow, &oh); }
    float px = float(wx) * float(ow) / float(ww), py = float(wy) * float(oh) / float(wh);
    sx = dst_.w ? int((px - float(dst_.x)) * kScreenW / float(dst_.w)) : 0;
    sy = dst_.h ? int((py - float(dst_.y)) * kScreenH / float(dst_.h)) : 0;
    sx = std::clamp(sx, 0, kScreenW - 1);
    sy = std::clamp(sy, 0, kScreenH - 1);
}

} // namespace jackraubbit

namespace jackraubbit {

int Screen::sys_text(const std::string& s, int x, int y, uint8_t color) {
    int cx = x;
    for (unsigned char ch : s) {
        if (ch < 32 || ch > 126) ch = '?';
        const uint8_t* g = kSysFont[ch - 32];
        for (int r = 0; r < kSysFontH; ++r)
            for (int b = 0; b < kSysFontW; ++b)
                if (g[r] & (0x80 >> b)) pixel(cx + b, y + r, color);
        cx += kSysFontW;
    }
    return cx - x;
}

} // namespace jackraubbit
