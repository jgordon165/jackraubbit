#include "formats/reader.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace jackraubbit {

Bytes read_file(const std::string& path) {
    Bytes out;
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return out;
    uint8_t buf[8192];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) out.insert(out.end(), buf, buf + n);
    std::fclose(f);
    return out;
}

uint8_t Reader::u8() {
    if (pos_ >= d_.size()) { ok_ = false; return 0; }
    return d_[pos_++];
}

uint16_t Reader::u16() {
    uint16_t lo = u8();
    return uint16_t(lo | (u8() << 8));
}

uint32_t Reader::u32() {
    uint32_t lo = u16();
    return lo | (uint32_t(u16()) << 16);
}

std::string Reader::str(size_t n) {
    std::string s;
    for (size_t i = 0; i < n; ++i) {
        char c = char(u8());
        s += c;
    }
    auto z = s.find('\0');
    if (z != std::string::npos) s.resize(z);
    return s;
}

std::string Reader::pstr(size_t field) {
    size_t len = u8();
    size_t take = std::min(len, field);
    std::string s = str(take);
    if (field > take) skip(long(field - take));
    return s;
}

std::string Reader::lstr() {
    size_t len = u8();
    return str(len);
}

Bytes Reader::block(size_t n) {
    Bytes b;
    size_t take = std::min(n, d_.size() - std::min(pos_, d_.size()));
    if (take < n) ok_ = false;
    b.assign(d_.begin() + long(pos_), d_.begin() + long(pos_ + take));
    pos_ += take;
    b.resize(n, 0);
    return b;
}

Bytes unrle(const uint8_t* src, size_t n, size_t length) {
    Bytes out(length, 0);
    size_t i = 0, o = 0;
    while (o < length && i < n) {
        uint8_t code = src[i++];
        size_t amount = code & 0x7F;
        if (code & 0x80) {
            if (i >= n) break;
            uint8_t v = src[i++];
            size_t k = std::min(amount, length - o);
            std::memset(out.data() + o, v, k);
            o += k;
        } else if (amount) {
            size_t k = std::min({amount, length - o, n - i});
            std::memcpy(out.data() + o, src + i, k);
            i += amount;
            o += k;
        } else {
            if (i < n) out[o++] = src[i++];
            break;
        }
    }
    return out;
}

Bytes Reader::rle(size_t length) {
    size_t size = u16();
    size_t start = pos_;
    size_t avail = std::min(size, d_.size() - std::min(start, d_.size()));
    if (avail < size) ok_ = false;
    Bytes out = unrle(d_.data() + start, avail, length);
    seek(start + avail);
    return out;
}

void Reader::skip_rle() {
    size_t size = u16();
    skip(long(size));
}

Palette vga_palette(const uint8_t* p) {
    Palette out{};
    for (size_t i = 0; i < 768; ++i) {
        uint8_t v = uint8_t(p[i] & 63);
        out[i] = uint8_t((v << 2) | (v >> 4));
    }
    return out;
}

Palette Reader::palette(bool raw) {
    Bytes b = raw ? block(768) : rle(768);
    return vga_palette(b.data());
}

Bytes unplane(const Bytes& planar) {
    const size_t n = planar.size(), q = n / 4;
    Bytes out(n, 0);
    if (!q) return planar;
    for (size_t i = 0; i < n; ++i) {
        size_t src = (i >> 2) + (i & 3) * q;
        if (src < n) out[i] = planar[src];
    }
    return out;
}

} // namespace jackraubbit
