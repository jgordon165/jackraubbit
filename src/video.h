// The 320x200 8-bit screen (VGA mode 13h) and how it reaches the window.
#pragma once
#include <vector>
#include <SDL.h>

#include <array>
#include <cstdint>
#include <string>

#include "formats/jazz.h"

namespace jackraubbit {

constexpr int kScreenW = 320, kScreenH = 200;

struct Clip { int x0 = 0, y0 = 0, x1 = kScreenW, y1 = kScreenH; };

class Screen {
public:
    std::array<uint8_t, kScreenW * kScreenH> px{};
    Palette pal{};
    float fade = 1.0f;   // 0 = black, 1 = full palette
    float flash = 0.0f;  // 0 = none, 1 = all white
    Clip clip;

private:
    void build_shades();
    std::array<std::array<uint8_t, 256>, 5> shades_{};
    bool shade_valid_ = false;

public:

    void clear(uint8_t c) { px.fill(c); }
    void rect(int x, int y, int w, int h, uint8_t c);
    void pixel(int x, int y, uint8_t c);
    // flip: bit0 = mirror horizontally, bit1 = vertically.
    // remap: if >= 0, every opaque pixel is drawn with that colour (flash).
    // lut: if given, 256 entries: each pixel's colour is looked up (recolours).
    void image(const Image& im, int x, int y, int flip = 0, int remap = -1, const uint8_t* lut = nullptr);
    // A 32x32 tile (key 127 transparent unless opaque).
    void tile(const uint8_t* px, int x, int y, bool opaque);
    // remap >= 0: every glyph pixel in that colour; -1: the font's own.
    // lut: 256 entries, each glyph colour's replacement (the menus' highlight).
    int text(const Font& f, const std::string& s, int x, int y, int remap = -1, const uint8_t* lut = nullptr);   // returns width
    // Darken (level < 0) or lighten (level > 0) what's already on screen in
    // a rectangle, through the nearest palette colours: the original windows'
    // bevels and shadows. Levels -2..2.
    void shade(int x, int y, int w, int h, int level);
    void palette_changed() { shade_valid_ = false; }
    static int text_width(const Font& f, const std::string& s);
    // The built-in 5x8 font (builtin_font.h), for when the game's own fonts
    // aren't there. Returns the width drawn.
    int sys_text(const std::string& s, int x, int y, uint8_t color);
};

class Window {
public:
    bool open(const char* title, int scale, bool fullscreen, bool headless);
    void close();
    void present(const Screen& s);
    void toggle_fullscreen();
    // Maps a window position to screen pixels (for the mouse).
    void to_screen(int wx, int wy, int& sx, int& sy) const;
    bool headless() const { return headless_; }

private:
    SDL_Window* win_ = nullptr;
    SDL_Renderer* ren_ = nullptr;
    SDL_Texture* tex_ = nullptr;
public:
    SDL_Renderer* renderer() const { return ren_; }
private:
    std::vector<uint32_t> frame_;   // the converted frame, uploaded whole
    SDL_Rect dst_{0, 0, kScreenW, kScreenH};
    bool headless_ = false;
};

} // namespace jackraubbit
