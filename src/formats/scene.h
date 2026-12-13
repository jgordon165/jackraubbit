// Cutscenes (*.0SC): the startup intro, instructions, order info, the end of
// a level and of an episode. "Digital Dimensions" files holding pages
// (scripts: backgrounds or an animation, texts, music, timing) and data
// items (pictures, palettes, animations). See docs/formats.md.
#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "formats/jazz.h"

namespace jackraubbit {

constexpr int kSceneW = 320, kSceneH = 200;

struct SceneText {
    Bytes text;                 // glyph numbers, not ASCII
    int alignment = 0;          // 0 left, 1 right, 2 centre
    int font = -1;              // a font id defined by the scene
    int x = -1, y = -1;         // a new position, or -1
    int rect_x = -1, rect_y = -1, rect_w = 0, rect_h = 0;   // a new text box, or rect_x -1
    int extra_line = -1;        // extra line spacing from here on, or -1
    int colour = 0;             // added to the glyphs' colours (0: as they are)
    int shadow = -1;            // shadow colour, or -1 none
};

struct ScenePage {
    std::vector<std::array<int, 3>> backgrounds;   // x, y, image id
    int anim_loops = 0, anim_speed = 0, anim = -1;
    int next_after_anim = 0;
    int time = 0;               // seconds; 0 or 256: wait for a key
    std::string music;
    int palette = 0;
    bool yes_no = false, stop_music = false;
    int fade = 255;             // fade time (ms)
    int transition = 0;
    std::vector<SceneText> texts;
};

struct SceneFrame { int type = 0; Bytes data; int sound = 0; };   // sound: 1-based in the anim's list

struct SceneAnim {
    bool has_background = false;
    Bytes background;           // 320x200
    std::vector<SceneFrame> frames;
    std::vector<std::string> sounds;
    bool reverse = false;
};

struct Scene {
    std::vector<ScenePage> pages;
    std::map<int, Palette> palettes;
    std::map<int, Image> images;
    std::map<int, SceneAnim> anims;
    std::map<int, std::string> fonts;   // id -> FONT2 / FONTBIG / FONTINY / FONTMN1 / FONTMN2
};

bool decode_scene(const Bytes& data, Scene& out, std::string* err = nullptr);

// Applies one animation frame to a 320x200 picture (frames only hold what
// changes). Unknown frame types do nothing.
void apply_scene_frame(const SceneFrame& f, uint8_t* pixels);

// ---- PLANET.xxx: "now approaching" ------------------------------------------------
struct Planet {
    int id = 0;
    std::string name;
    Palette palette{};
    Image image;                // 64x55, colour 0 transparent
};
bool decode_planet(const Bytes& data, Planet& out);

} // namespace jackraubbit
