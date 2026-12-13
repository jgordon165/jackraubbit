#include "formats/datadir.h"

#include <cctype>

#include "formats/fsx.h"

namespace jackraubbit {

namespace {
bool same_nocase(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (std::toupper(static_cast<unsigned char>(a[i])) != std::toupper(static_cast<unsigned char>(b[i]))) return false;
    return true;
}
}  // namespace

bool DataDir::open(const std::string& dir) {
    dir_ = dir;
    names_ = fsx::list(dir);
    return !names_.empty();
}

std::string DataDir::path(const std::string& name) const {
    if (name.empty() || name.find('/') != std::string::npos || name.find('\\') != std::string::npos) return {};
    for (const auto& n : names_)
        if (same_nocase(n, name)) return fsx::join(dir_, n);
    return {};
}

Bytes DataDir::read(const std::string& name) const {
    std::string p = path(name);
    return p.empty() ? Bytes{} : read_file(p);
}

std::string DataDir::missing(const std::string& dir) {
    DataDir d;
    d.open(dir);
    for (const char* n : {"MENU.000", "PANEL.000", "MAINCHAR.000", "BLOCKS.000", "SPRITES.000", "LEVEL0.000", "SOUNDS.000"})
        if (!d.has(n)) return n;
    return {};
}

} // namespace jackraubbit
