// Reading Jazz Jackrabbit's data files (Digital Dimensions' formats, 1994).
//
// Everything is little-endian. Most blocks are run-length encoded ("RLE
// blocks"): a u16 size, then `size` bytes of codes:
//   1nnnnnnn v      n copies of byte v
//   0nnnnnnn ...    n bytes copied as they are (n > 0)
//   00000000 v      one last byte v; the block ends
// Palettes are 768 bytes of 6-bit VGA levels. Sprites and some images store
// their pixels in four planes (mode X): byte i of the block is pixel
// (i % (n/4)) * 4 + i / (n/4). See docs/formats.md.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace jackraubbit {

using Bytes = std::vector<uint8_t>;
using Palette = std::array<uint8_t, 768>;   // 8-bit RGB

// Reads a whole file. Empty on failure.
Bytes read_file(const std::string& path);

class Reader {
public:
    explicit Reader(const Bytes& b) : d_(b) {}
    size_t size() const { return d_.size(); }
    size_t tell() const { return pos_; }
    bool eof() const { return pos_ >= d_.size(); }
    bool ok() const { return ok_; }
    void seek(size_t p) { if (p > d_.size()) { ok_ = false; p = d_.size(); } pos_ = p; }
    void skip(long n) { seek(size_t(long(pos_) + n)); }

    uint8_t u8();
    uint16_t u16();
    int16_t s16() { return int16_t(u16()); }
    uint32_t u32();
    std::string str(size_t n);          // n raw bytes, cut at the first NUL
    std::string pstr(size_t field);     // length byte + text, in a `field`-byte area (length byte not counted)
    std::string lstr();                 // length byte + text (any length)
    Bytes block(size_t n);

    // An RLE block (u16 size first), decoded to exactly `length` bytes
    // (zero-filled if the codes run short). The position moves past the
    // whole block, by its size.
    Bytes rle(size_t length);
    // Skips an RLE block.
    void skip_rle();
    // A palette in an RLE block (or `raw`: 768 bytes).
    Palette palette(bool raw = false);

private:
    const Bytes& d_;
    size_t pos_ = 0;
    bool ok_ = true;
};

// Decodes the codes of an RLE block (without its size) into `length` bytes.
Bytes unrle(const uint8_t* src, size_t n, size_t length);

// 6-bit VGA levels (0..63) to 8-bit, filling the low bits as the original's
// DAC did.
Palette vga_palette(const uint8_t* six_bit);

// Four-plane (mode X) pixel order to linear: n must be a multiple of 4.
Bytes unplane(const Bytes& planar);

} // namespace jackraubbit
