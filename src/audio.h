// Sound effect mixer (8 voices of 8-bit samples, resampled to the device)
// and the music.
#pragma once
#include <SDL.h>

#include "compat_mutex.h"
#include <vector>

#include "music.h"

namespace jackraubbit {

struct Sound {
    int rate = 11025;
    std::vector<int8_t> samples;   // signed 8-bit mono, as in SOUNDS.000
};

class Audio {
public:
    bool open();
    void close();
    int add(Sound s);   // returns a sound id
    // vol 0..1, pan -1..1. The same effect already playing is restarted
    // rather than stacked.
    void play(int id, float vol, float pan);
    bool playing(int id);
    void stop_all();
    float master = 1.0f;          // sound effects
    float music_volume = 0.7f;
    void set_music_tempo(float t) { music_.tempo.store(t, std::memory_order_relaxed); }

    bool play_music(const std::vector<uint8_t>& module, bool loop);
    void stop_music();
    bool music_playing();
    int rate() const { return rate_; }

private:
    static void callback(void* self, Uint8* out, int len);
    struct Voice { int id = -1; double pos = 0, step = 0; float l = 0, r = 0; };
    SDL_AudioDeviceID dev_ = 0;
    int rate_ = 44100;
    std::vector<Sound> sounds_;
    ModMusic music_;
    Voice voices_[8];
    compat::Mutex mu_;
};

} // namespace jackraubbit
