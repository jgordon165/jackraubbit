#include "music.h"

#include <xmp.h>

namespace jackraubbit {

ModMusic::ModMusic() { ctx_ = xmp_create_context(); }

ModMusic::~ModMusic() {
    stop();
    if (ctx_) xmp_free_context(static_cast<xmp_context>(ctx_));
}

bool ModMusic::play(const std::vector<uint8_t>& module, int rate, bool loop) {
    stop();
    auto* c = static_cast<xmp_context>(ctx_);
    if (!c || module.empty()) return false;
    if (xmp_load_module_from_memory(c, module.data(), long(module.size())) != 0) return false;
    loaded_ = true;
    if (xmp_start_player(c, rate, 0) != 0) { stop(); return false; }
    xmp_set_player(c, XMP_PLAYER_INTERP, XMP_INTERP_SPLINE);
    xmp_set_player(c, XMP_PLAYER_AMP, 2);
    applied_tempo_ = 1.0f;
    loop_ = loop;
    playing_ = true;
    return true;
}

void ModMusic::stop() {
    auto* c = static_cast<xmp_context>(ctx_);
    if (!c) return;
    if (playing_) xmp_end_player(c);
    if (loaded_) xmp_release_module(c);
    playing_ = loaded_ = false;
}

void ModMusic::render(float* out, int frames, float gain) {
    if (!playing_) return;
    auto* c = static_cast<xmp_context>(ctx_);
    float t = tempo.load(std::memory_order_relaxed);
    if (t != applied_tempo_) {
        xmp_set_tempo_factor(c, 1.0 / double(t));
        applied_tempo_ = t;
    }
    buf_.resize(size_t(frames) * 2);
    // loop: 0 = forever; 1 = stop at the end.
    if (xmp_play_buffer(c, buf_.data(), frames * 4, loop_ ? 0 : 1) != 0) {
        playing_ = false;
        return;
    }
    const float k = gain / 32768.0f;
    for (size_t i = 0; i < buf_.size(); ++i) out[i] += float(buf_[i]) * k;
}

} // namespace jackraubbit
