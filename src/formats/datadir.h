// The game's data folder: the original files, looked up by name whatever
// their case (DOS names are upper case; copies made elsewhere often aren't).
#pragma once
#include <string>
#include <vector>

#include "formats/reader.h"

namespace jackraubbit {

class DataDir {
public:
    // Lists `dir`. Returns false if it can't be read.
    bool open(const std::string& dir);
    const std::string& dir() const { return dir_; }
    // The full path of `name` in the folder, or "" if it isn't there.
    std::string path(const std::string& name) const;
    bool has(const std::string& name) const { return !path(name).empty(); }
    Bytes read(const std::string& name) const;
    const std::vector<std::string>& names() const { return names_; }

    // The files a folder needs to be Jazz Jackrabbit's (shareware or
    // registered): returns the first one missing, or "".
    static std::string missing(const std::string& dir);

private:
    std::string dir_;
    std::vector<std::string> names_;
};

} // namespace jackraubbit
