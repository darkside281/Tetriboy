#pragma once
#include "game.hpp"
#include <SDL2/SDL.h>
#include <cstdint>
#include <vector>

enum class BgmMode {
    Chiptune1 = 0,
    Chiptune2 = 1,
    Chiptune3 = 2,
    ChiptuneMix = 3,
    Piano = 4,
    Off = 5
};

class AudioEngine {
public:
    AudioEngine();
    ~AudioEngine();

    bool init();
    void play_sfx(SfxEvent ev);
    void set_sfx_enabled(bool en);
    void set_bgm_mode(BgmMode mode);
    void set_bgm_playing(bool playing);
    void set_title_music(bool on_title);

    bool sfx_enabled() const { return sfx_enabled_; }
    BgmMode bgm_mode() const { return bgm_mode_; }
    bool has_piano() const { return !ogg_tracks_[3].empty(); }

private:
    struct Voice {
        bool active = false;
        double phase = 0.0;
        double freq_start = 440.0;
        double freq_end = 440.0;
        double elapsed = 0.0;
        double duration = 0.1;
        double volume = 0.2;
        double duty = 0.5;
        bool is_noise = false;
    };

    SDL_AudioDeviceID dev_ = 0;
    bool initialized_ = false;
    bool sfx_enabled_ = true;
    BgmMode bgm_mode_ = BgmMode::Chiptune1;
    bool bgm_playing_ = false;
    bool title_music_ = false;

    std::array<std::vector<float>, 4> ogg_tracks_; // 0..2: Chiptune01..03, 3: piano
    size_t ogg_pos_ = 0;
    void load_ogg(const char* name, std::vector<float>& out);

    std::vector<Voice> voices_;
    uint32_t noise_state_ = 0x12345678u;

    // BGM sequencer state
    double bgm_timer_ = 0.0;
    double bgm_track_elapsed_ = 0.0;
    size_t bgm_step_ = 0;
    int active_mix_track_ = 0;
    uint32_t bgm_rng_ = 0x9E3779B9u;
    double bgm_phase_mel_ = 0.0;
    double bgm_phase_bass_ = 0.0;

    static void audio_callback(void* userdata, Uint8* stream, int len);
    void mix(float* out, int frames);
    void add_voice(double f0, double f1, double dur, double vol, double duty, bool noise = false);
};
