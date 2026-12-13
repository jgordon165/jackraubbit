// Music: Jazz Jackrabbit's songs are PSM modules (Epic MegaGames MASI), as
// played by the original's sound system. libxmp (MIT) plays them.
//
// No SDL here, so the tests render it directly; the mixer (audio.cpp) calls
// render() from the audio thread, under its lock.
#pragma once
#include <atomic>
#include <cstdint>
#include <vector>

namespace jackraubbit {

class ModMusic {
public:
    ModMusic();
    ~ModMusic();
    ModMusic(const ModMusic&) = delete;
    ModMusic& operator=(const ModMusic&) = delete;

    // Loads a module from memory and starts it at `rate` Hz. False if libxmp
    // can't read it.
    bool play(const std::vector<uint8_t>& module, int rate, bool loop);
    void stop();
    bool playing() const { return playing_; }

    // Adds `frames` stereo frames to `out` (interleaved L/R), scaled by `gain`.
    void render(float* out, int frames, float gain);

    // Tempo as a multiple of the original's (fast feet plays the music
    // faster). 1.0 = normal.
    std::atomic<float> tempo{1.0f};

private:
    void* ctx_ = nullptr;     // xmp_context
    bool loaded_ = false, playing_ = false, loop_ = true;
    float applied_tempo_ = 1.0f;
    std::vector<int16_t> buf_;
};

} // namespace jackraubbit
