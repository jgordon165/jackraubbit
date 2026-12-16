#pragma once
#include "lua_inc.h"

#include <string>

#include "audio.h"
#include "formats/datadir.h"
#include "input.h"
#include "video.h"

namespace jackraubbit {

struct Engine {
    DataDir data;
    std::string data_error;   // why no data was found, for the no-data screen
    std::string scripts_dir;  // where scripts/ is (its sprites/ too)
    Screen screen;
    Window window;
    Audio audio;
    Input input;
    // Game steps a second. The original moves everything in steps of 1/64 s.
    int tick_rate = 64;
    bool quit = false;
    bool smooth = false;      // draw every displayed frame (alpha between steps)
    double alpha = 0.0;
    bool audio_ok = false;
};

// Registers the `jazz` table (functions listed at the end of lua_api.cpp).
void register_lua_api(lua_State* L, Engine* e);

} // namespace jackraubbit
