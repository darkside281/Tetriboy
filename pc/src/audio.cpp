#include "audio.hpp"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <vector>
#include <vorbis/vorbisfile.h>

namespace {

constexpr int SAMPLE_RATE = 44100;

struct BgmNote {
    double mel_hz;
    double bass_hz;
    double beats;
};

// Helper to build ~2-minute evolving multi-section chiptune tracks
struct Section {
    std::vector<BgmNote> notes;
};

void append_section(std::vector<BgmNote>& dst, const std::vector<BgmNote>& src,
                    double mel_mul = 1.0, double bass_mul = 1.0) {
    for (const auto& n : src) {
        dst.push_back({n.mel_hz * mel_mul, n.bass_hz * bass_mul, n.beats});
    }
}

std::vector<BgmNote> build_track_1() {
    // ~285 beats (~121s at 2.35 BPS): Intro -> A1 -> A2 -> B -> C -> Breakdown -> A_high -> D -> Outro
    const std::vector<BgmNote> intro = {
        {440.00, 110.00, 1.0}, {523.25, 110.00, 1.0}, {659.25, 130.81, 1.0}, {523.25, 130.81, 1.0},
        {587.33, 146.83, 1.0}, {659.25, 146.83, 1.0}, {493.88, 123.47, 1.5}, {0.0, 123.47, 0.5},
        {440.00, 110.00, 0.5}, {493.88, 110.00, 0.5}, {523.25, 130.81, 1.0}, {587.33, 146.83, 1.0}, {659.25, 164.81, 1.0},
        {783.99, 196.00, 1.0}, {880.00, 220.00, 1.5}, {0.0, 164.81, 0.5}
    };
    const std::vector<BgmNote> secA = {
        {659.25, 164.81, 1.0}, {493.88, 164.81, 0.5}, {523.25, 196.00, 0.5},
        {587.33, 220.00, 1.0}, {523.25, 196.00, 0.5}, {493.88, 164.81, 0.5},
        {440.00, 110.00, 1.0}, {440.00, 110.00, 0.5}, {523.25, 130.81, 0.5},
        {659.25, 164.81, 1.0}, {587.33, 146.83, 0.5}, {523.25, 130.81, 0.5},
        {493.88, 123.47, 1.5}, {523.25, 130.81, 0.5}, {587.33, 146.83, 1.0},
        {659.25, 164.81, 1.0}, {523.25, 130.81, 1.0}, {440.00, 110.00, 1.0},
        {440.00, 110.00, 1.0}, {0.0,    110.00, 1.0},
        {587.33, 146.83, 1.5}, {698.46, 174.61, 0.5}, {880.00, 220.00, 1.0},
        {783.99, 196.00, 0.5}, {698.46, 174.61, 0.5}, {659.25, 164.81, 1.5},
        {523.25, 130.81, 0.5}, {659.25, 164.81, 1.0}, {587.33, 146.83, 0.5},
        {523.25, 130.81, 0.5}, {493.88, 123.47, 1.0}, {493.88, 123.47, 0.5},
        {523.25, 130.81, 0.5}, {587.33, 146.83, 1.0}, {659.25, 164.81, 1.0},
        {523.25, 130.81, 1.0}, {440.00, 110.00, 1.0}, {440.00, 110.00, 1.0}
    };
    const std::vector<BgmNote> secB = {
        {659.25, 110.00, 2.0}, {523.25, 130.81, 2.0}, {587.33, 123.47, 2.0}, {493.88, 123.47, 2.0},
        {523.25, 110.00, 2.0}, {440.00, 110.00, 2.0}, {415.30, 103.83, 2.0}, {493.88, 123.47, 2.0},
        {659.25, 110.00, 2.0}, {523.25, 130.81, 2.0}, {587.33, 146.83, 2.0}, {493.88, 123.47, 2.0},
        {523.25, 130.81, 1.0}, {659.25, 164.81, 1.0}, {880.00, 220.00, 2.0}, {830.61, 207.65, 2.0}, {0.0, 164.81, 2.0}
    };
    const std::vector<BgmNote> secC = {
        {440.00, 110.00, 0.5}, {523.25, 110.00, 0.5}, {659.25, 130.81, 0.5}, {880.00, 130.81, 0.5},
        {783.99, 146.83, 0.5}, {698.46, 146.83, 0.5}, {659.25, 164.81, 0.5}, {587.33, 164.81, 0.5},
        {523.25, 130.81, 0.5}, {587.33, 130.81, 0.5}, {659.25, 164.81, 0.5}, {783.99, 164.81, 0.5},
        {698.46, 174.61, 1.0}, {659.25, 164.81, 1.0}, {587.33, 146.83, 1.0}, {523.25, 130.81, 1.0},
        {493.88, 123.47, 0.5}, {587.33, 123.47, 0.5}, {659.25, 146.83, 0.5}, {783.99, 146.83, 0.5},
        {698.46, 174.61, 0.5}, {659.25, 164.81, 0.5}, {587.33, 146.83, 0.5}, {523.25, 130.81, 0.5},
        {493.88, 123.47, 1.0}, {523.25, 130.81, 0.5}, {587.33, 146.83, 0.5}, {659.25, 164.81, 1.0},
        {587.33, 146.83, 0.5}, {523.25, 130.81, 0.5}, {493.88, 123.47, 1.0}, {415.30, 103.83, 1.0},
        {440.00, 110.00, 1.5}, {0.0, 110.00, 0.5}
    };
    const std::vector<BgmNote> breakdown = {
        {0.0, 110.00, 1.0}, {440.00, 110.00, 1.0}, {0.0, 130.81, 1.0}, {523.25, 130.81, 1.0},
        {0.0, 146.83, 1.0}, {587.33, 146.83, 1.0}, {0.0, 164.81, 1.0}, {659.25, 164.81, 1.0},
        {880.00, 174.61, 1.5}, {783.99, 174.61, 0.5}, {698.46, 174.61, 1.0}, {659.25, 164.81, 1.0},
        {587.33, 146.83, 1.5}, {523.25, 130.81, 0.5}, {493.88, 123.47, 2.0}
    };

    std::vector<BgmNote> out;
    append_section(out, intro);
    append_section(out, secA);
    append_section(out, secB);
    append_section(out, secC);
    append_section(out, breakdown);
    // Key-lift (+2 semitones, B minor) for energetic final act
    append_section(out, secA, 1.12246, 1.12246);
    append_section(out, secC, 1.12246, 1.12246);
    append_section(out, secB);
    append_section(out, intro);
    return out;
}

std::vector<BgmNote> build_track_2() {
    // "Cyber Pulse" (~300 beats, ~118s at 2.55 BPS)
    const std::vector<BgmNote> mainA = {
        {659.25, 164.81, 0.5}, {783.99, 164.81, 0.5}, {987.77, 164.81, 0.5}, {783.99, 164.81, 0.5},
        {659.25, 146.83, 0.5}, {739.99, 146.83, 0.5}, {880.00, 146.83, 1.0},
        {587.33, 130.81, 0.5}, {659.25, 130.81, 0.5}, {783.99, 130.81, 0.5}, {659.25, 130.81, 0.5},
        {587.33, 123.47, 0.5}, {659.25, 123.47, 0.5}, {739.99, 123.47, 1.0},
        {659.25, 164.81, 0.5}, {783.99, 164.81, 0.5}, {987.77, 164.81, 0.5}, {1174.66, 164.81, 0.5},
        {1318.51, 196.00, 1.0}, {1174.66, 196.00, 0.5}, {987.77, 196.00, 0.5},
        {880.00, 146.83, 0.5}, {987.77, 146.83, 0.5}, {783.99, 146.83, 0.5}, {739.99, 146.83, 0.5},
        {659.25, 164.81, 1.5}, {0.0, 164.81, 0.5}
    };
    const std::vector<BgmNote> bridge = {
        {523.25, 130.81, 1.0}, {659.25, 130.81, 0.5}, {783.99, 130.81, 0.5},
        {587.33, 146.83, 1.0}, {739.99, 146.83, 0.5}, {880.00, 146.83, 0.5},
        {659.25, 164.81, 1.0}, {783.99, 164.81, 0.5}, {987.77, 164.81, 0.5},
        {880.00, 146.83, 0.5}, {783.99, 146.83, 0.5}, {739.99, 123.47, 1.0},
        {659.25, 164.81, 1.5}, {0.0, 164.81, 0.5}
    };
    const std::vector<BgmNote> bassSolo = {
        {0.0, 164.81, 1.0}, {329.63, 164.81, 0.5}, {392.00, 164.81, 0.5},
        {493.88, 146.83, 1.0}, {440.00, 146.83, 0.5}, {392.00, 146.83, 0.5},
        {329.63, 130.81, 1.0}, {392.00, 130.81, 0.5}, {493.88, 130.81, 0.5},
        {587.33, 123.47, 1.5}, {0.0, 123.47, 0.5},
        {659.25, 164.81, 1.0}, {783.99, 196.00, 1.0}, {987.77, 220.00, 1.0}, {1174.66, 246.94, 1.0},
        {1318.51, 164.81, 2.0}, {0.0, 164.81, 2.0}
    };

    std::vector<BgmNote> out;
    append_section(out, bassSolo);
    append_section(out, mainA);
    append_section(out, bridge);
    append_section(out, mainA, 1.0, 0.5); // octave-down sub-bass pass
    append_section(out, bridge, 1.1892, 1.1892); // +3 semitones (G minor)
    append_section(out, mainA, 1.1892, 1.1892);
    append_section(out, bassSolo);
    append_section(out, mainA);
    append_section(out, bridge);
    append_section(out, mainA);
    return out;
}

std::vector<BgmNote> build_track_3() {
    // "Orbital Drift" (~275 beats, ~122s at 2.25 BPS)
    const std::vector<BgmNote> secA = {
        {523.25, 130.81, 1.0}, {659.25, 130.81, 0.5}, {783.99, 130.81, 0.5},
        {1046.50, 196.00, 1.0}, {987.77, 196.00, 0.5}, {783.99, 196.00, 0.5},
        {880.00, 174.61, 1.0}, {783.99, 174.61, 0.5}, {659.25, 174.61, 0.5},
        {587.33, 196.00, 1.5}, {0.0, 196.00, 0.5},
        {659.25, 164.81, 1.0}, {783.99, 164.81, 0.5}, {880.00, 164.81, 0.5},
        {783.99, 146.83, 1.0}, {659.25, 146.83, 0.5}, {587.33, 146.83, 0.5},
        {523.25, 130.81, 1.0}, {587.33, 196.00, 1.0}, {523.25, 130.81, 1.5}, {0.0, 130.81, 0.5}
    };
    const std::vector<BgmNote> secB = {
        {698.46, 174.61, 1.0}, {880.00, 174.61, 0.5}, {1046.50, 174.61, 0.5},
        {987.77, 196.00, 1.0}, {783.99, 196.00, 0.5}, {659.25, 196.00, 0.5},
        {698.46, 146.83, 1.0}, {587.33, 146.83, 0.5}, {659.25, 146.83, 0.5},
        {783.99, 196.00, 1.5}, {0.0, 196.00, 0.5},
        {523.25, 130.81, 0.5}, {659.25, 164.81, 0.5}, {783.99, 196.00, 0.5}, {1046.50, 130.81, 0.5},
        {783.99, 196.00, 1.0}, {523.25, 130.81, 1.0}
    };
    const std::vector<BgmNote> secC = {
        {440.00, 110.00, 1.5}, {523.25, 110.00, 0.5}, {659.25, 130.81, 1.0}, {587.33, 130.81, 1.0},
        {523.25, 146.83, 1.5}, {587.33, 146.83, 0.5}, {659.25, 164.81, 2.0},
        {698.46, 174.61, 1.5}, {880.00, 174.61, 0.5}, {783.99, 196.00, 1.0}, {659.25, 196.00, 1.0},
        {587.33, 146.83, 2.0}, {783.99, 196.00, 2.0}
    };

    std::vector<BgmNote> out;
    append_section(out, secA);
    append_section(out, secB);
    append_section(out, secC);
    append_section(out, secA, 1.12246, 1.12246); // D major lift
    append_section(out, secB, 1.12246, 1.12246);
    append_section(out, secC);
    append_section(out, secA);
    append_section(out, secB);
    append_section(out, secA);
    return out;
}

constexpr double TEMPO_1 = 2.35;
constexpr double TEMPO_2 = 2.55;
constexpr double TEMPO_3 = 2.25;
const std::vector<BgmNote> BGM_SEQ_1 = build_track_1();
const std::vector<BgmNote> BGM_SEQ_2 = build_track_2();
const std::vector<BgmNote> BGM_SEQ_3 = build_track_3();

} // namespace

AudioEngine::AudioEngine() {
    voices_.resize(16);
}

AudioEngine::~AudioEngine() {
    if (dev_ != 0) {
        SDL_CloseAudioDevice(dev_);
    }
}

bool AudioEngine::init() {
    load_ogg("Chiptune01.ogg", ogg_tracks_[0]);
    load_ogg("Chiptune02.ogg", ogg_tracks_[1]);
    load_ogg("Chiptune03.ogg", ogg_tracks_[2]);
    load_ogg("piano.ogg", ogg_tracks_[3]);
    SDL_AudioSpec want{};
    want.freq = SAMPLE_RATE;
    want.format = AUDIO_F32SYS;
    want.channels = 1;
    want.samples = 1024;
    want.callback = &AudioEngine::audio_callback;
    want.userdata = this;

    SDL_AudioSpec have{};
    dev_ = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
    if (dev_ == 0) {
        return false;
    }
    initialized_ = true;
    SDL_PauseAudioDevice(dev_, 0);
    return true;
}

void AudioEngine::set_sfx_enabled(bool en) {
    if (!initialized_) return;
    SDL_LockAudioDevice(dev_);
    sfx_enabled_ = en;
    SDL_UnlockAudioDevice(dev_);
}

void AudioEngine::load_ogg(const char* name, std::vector<float>& out) {
    std::string rel = std::string("assets/") + name;
    std::string abs = std::string("/home/david/.gemini/antigravity/scratch/tetriboy/assets/") + name;
    const char* candidates[] = {rel.c_str(), abs.c_str()};
    OggVorbis_File vf{};
    bool opened = false;
    for (const char* path : candidates) {
        if (std::filesystem::exists(path) && ov_fopen(path, &vf) == 0) {
            opened = true;
            break;
        }
    }
    if (!opened) return;

    vorbis_info* vi = ov_info(&vf, -1);
    int channels = vi ? vi->channels : 2;
    long rate = vi ? vi->rate : SAMPLE_RATE;

    std::vector<float> raw;
    char buf[4096];
    int bitstream = 0;
    while (true) {
        long n = ov_read(&vf, buf, sizeof(buf), 0, 2, 1, &bitstream);
        if (n <= 0) break;
        const int16_t* samples = reinterpret_cast<const int16_t*>(buf);
        long count = n / 2;
        if (channels >= 2) {
            for (long i = 0; i + 1 < count; i += channels) {
                raw.push_back((samples[i] + samples[i + 1]) * (0.5f / 32768.0f));
            }
        } else {
            for (long i = 0; i < count; ++i) {
                raw.push_back(samples[i] / 32768.0f);
            }
        }
    }
    ov_clear(&vf);

    if (rate == SAMPLE_RATE || raw.empty()) {
        out = std::move(raw);
    } else {
        // Linear resample to 44100 Hz
        double ratio = static_cast<double>(rate) / static_cast<double>(SAMPLE_RATE);
        size_t out_len = static_cast<size_t>(raw.size() / ratio);
        out.resize(out_len);
        for (size_t i = 0; i < out_len; ++i) {
            double src = i * ratio;
            size_t idx = static_cast<size_t>(src);
            double frac = src - idx;
            float s0 = raw[idx];
            float s1 = (idx + 1 < raw.size()) ? raw[idx + 1] : s0;
            out[i] = static_cast<float>(s0 + (s1 - s0) * frac);
        }
    }
}

void AudioEngine::set_bgm_mode(BgmMode mode) {
    if (!initialized_) {
        bgm_mode_ = mode;
        return;
    }
    SDL_LockAudioDevice(dev_);
    if (bgm_mode_ != mode) {
        bgm_mode_ = mode;
        bgm_step_ = 0;
        bgm_timer_ = 0.0;
        bgm_track_elapsed_ = 0.0;
        ogg_pos_ = 0;
        if (mode == BgmMode::ChiptuneMix) {
            bgm_rng_ = bgm_rng_ * 1664525u + 1013904223u;
            active_mix_track_ = static_cast<int>((bgm_rng_ >> 16) % 3);
        }
    }
    SDL_UnlockAudioDevice(dev_);
}

void AudioEngine::set_bgm_playing(bool playing) {
    if (!initialized_) return;
    SDL_LockAudioDevice(dev_);
    if (!bgm_playing_ && playing) {
        bgm_timer_ = 0.0;
        bgm_track_elapsed_ = 0.0;
        bgm_step_ = 0;
        ogg_pos_ = 0;
    }
    bgm_playing_ = playing;
    SDL_UnlockAudioDevice(dev_);
}

void AudioEngine::set_title_music(bool on_title) {
    if (!initialized_) return;
    SDL_LockAudioDevice(dev_);
    if (!title_music_ && on_title) {
        bgm_timer_ = 0.0;
        bgm_step_ = 0;
    }
    title_music_ = on_title;
    SDL_UnlockAudioDevice(dev_);
}

void AudioEngine::add_voice(double f0, double f1, double dur, double vol, double duty, bool noise) {
    for (auto& v : voices_) {
        if (!v.active) {
            v.active = true;
            v.phase = 0.0;
            v.freq_start = f0;
            v.freq_end = f1;
            v.elapsed = 0.0;
            v.duration = dur;
            v.volume = vol;
            v.duty = duty;
            v.is_noise = noise;
            return;
        }
    }
}

void AudioEngine::play_sfx(SfxEvent ev) {
    if (!initialized_ || !sfx_enabled_) return;
    SDL_LockAudioDevice(dev_);
    switch (ev) {
        case SfxEvent::Move:
            add_voice(520.0, 560.0, 0.032, 0.09, 0.25);
            break;
        case SfxEvent::Rotate:
            add_voice(660.0, 880.0, 0.050, 0.11, 0.25);
            break;
        case SfxEvent::SoftDrop:
            add_voice(260.0, 220.0, 0.025, 0.06, 0.50);
            break;
        case SfxEvent::HardDrop:
            add_voice(180.0, 65.0, 0.09, 0.18, 0.50);
            add_voice(100.0, 50.0, 0.06, 0.12, 0.50, true);
            break;
        case SfxEvent::Hold:
            add_voice(440.0, 660.0, 0.065, 0.10, 0.25);
            break;
        case SfxEvent::LineClear:
            add_voice(523.25, 783.99, 0.14, 0.16, 0.25);
            add_voice(783.99, 1046.50, 0.18, 0.14, 0.50);
            break;
        case SfxEvent::Tetris:
            add_voice(523.25, 1046.50, 0.24, 0.20, 0.25);
            add_voice(659.25, 1318.51, 0.28, 0.16, 0.50);
            break;
        case SfxEvent::LevelUp:
            add_voice(587.33, 1174.66, 0.22, 0.16, 0.25);
            break;
        case SfxEvent::GameOver:
            add_voice(440.0, 110.0, 0.45, 0.20, 0.50);
            break;
    }
    SDL_UnlockAudioDevice(dev_);
}

void AudioEngine::audio_callback(void* userdata, Uint8* stream, int len) {
    auto* self = static_cast<AudioEngine*>(userdata);
    int frames = len / static_cast<int>(sizeof(float));
    self->mix(reinterpret_cast<float*>(stream), frames);
}

void AudioEngine::mix(float* out, int frames) {
    const double dt = 1.0 / static_cast<double>(SAMPLE_RATE);

    for (int i = 0; i < frames; ++i) {
        double sample = 0.0;

        // Title screen classic chiptune theme OR In-game BGM
        if (title_music_ && !bgm_playing_ && bgm_mode_ != BgmMode::Off) {
            if (bgm_step_ >= BGM_SEQ_1.size()) bgm_step_ = 0;
            const auto& note = BGM_SEQ_1[bgm_step_];
            double note_dur = note.beats / TEMPO_1;
            bgm_timer_ += dt;
            if (bgm_timer_ >= note_dur) {
                bgm_timer_ -= note_dur;
                bgm_step_ = (bgm_step_ + 1) % BGM_SEQ_1.size();
            }
            double env = std::max(0.0, 1.0 - (bgm_timer_ / note_dur) * 0.65);
            if (note.mel_hz > 0.0) {
                bgm_phase_mel_ += note.mel_hz * dt;
                if (bgm_phase_mel_ >= 1.0) bgm_phase_mel_ -= 1.0;
                double sq = (bgm_phase_mel_ < 0.25) ? 1.0 : -1.0;
                sample += sq * 0.045 * env;
            }
            if (note.bass_hz > 0.0) {
                bgm_phase_bass_ += note.bass_hz * dt;
                if (bgm_phase_bass_ >= 1.0) bgm_phase_bass_ -= 1.0;
                double tri = 4.0 * std::abs(bgm_phase_bass_ - 0.5) - 1.0;
                sample += tri * 0.055;
            }
        } else if (bgm_playing_ && bgm_mode_ != BgmMode::Off) {
            int track = (bgm_mode_ == BgmMode::Piano)
                ? 3
                : ((bgm_mode_ == BgmMode::ChiptuneMix) ? active_mix_track_ : static_cast<int>(bgm_mode_));
            const auto& pcm = ogg_tracks_[track];
            if (!pcm.empty()) {
                if (ogg_pos_ >= pcm.size()) ogg_pos_ = 0;
                sample += pcm[ogg_pos_] * 0.45;
                ogg_pos_++;
                if (ogg_pos_ >= pcm.size()) {
                    ogg_pos_ = 0;
                    if (bgm_mode_ == BgmMode::ChiptuneMix) {
                        bgm_rng_ = bgm_rng_ * 1664525u + 1013904223u;
                        int offset = 1 + static_cast<int>((bgm_rng_ >> 16) % 2);
                        active_mix_track_ = (active_mix_track_ + offset) % 3;
                    }
                }
            } else if (bgm_mode_ != BgmMode::Piano) {
                const auto& seq = (track == 1) ? BGM_SEQ_2 : ((track == 2) ? BGM_SEQ_3 : BGM_SEQ_1);
                double bps = (track == 1) ? TEMPO_2 : ((track == 2) ? TEMPO_3 : TEMPO_1);
                if (bgm_step_ >= seq.size()) bgm_step_ = 0;
                const auto& note = seq[bgm_step_];
                double note_dur = note.beats / bps;
                bgm_timer_ += dt;
                bgm_track_elapsed_ += dt;
                if (bgm_timer_ >= note_dur) {
                    bgm_timer_ -= note_dur;
                    bgm_step_++;
                    if (bgm_step_ >= seq.size()) {
                        bgm_step_ = 0;
                        if (bgm_mode_ == BgmMode::ChiptuneMix && bgm_track_elapsed_ >= 120.0) {
                            bgm_track_elapsed_ = 0.0;
                            bgm_rng_ = bgm_rng_ * 1664525u + 1013904223u;
                            int offset = 1 + static_cast<int>((bgm_rng_ >> 16) % 2);
                            active_mix_track_ = (active_mix_track_ + offset) % 3;
                        }
                    }
                }

                double env = std::max(0.0, 1.0 - (bgm_timer_ / note_dur) * 0.65);
                if (note.mel_hz > 0.0) {
                    bgm_phase_mel_ += note.mel_hz * dt;
                    if (bgm_phase_mel_ >= 1.0) bgm_phase_mel_ -= 1.0;
                    double sq = (bgm_phase_mel_ < 0.25) ? 1.0 : -1.0;
                    sample += sq * 0.055 * env;
                }
                if (note.bass_hz > 0.0) {
                    bgm_phase_bass_ += note.bass_hz * dt;
                    if (bgm_phase_bass_ >= 1.0) bgm_phase_bass_ -= 1.0;
                    double tri = 4.0 * std::abs(bgm_phase_bass_ - 0.5) - 1.0;
                    sample += tri * 0.065;
                }
            }
        }

        // SFX voices
        for (auto& v : voices_) {
            if (!v.active) continue;
            double t = v.elapsed / v.duration;
            if (t >= 1.0) {
                v.active = false;
                continue;
            }
            double env = (1.0 - t) * (1.0 - t);
            double s = 0.0;
            if (v.is_noise) {
                noise_state_ = noise_state_ * 1664525u + 1013904223u;
                s = ((noise_state_ >> 16) & 1) ? 1.0 : -1.0;
            } else {
                double freq = v.freq_start + (v.freq_end - v.freq_start) * t;
                v.phase += freq * dt;
                if (v.phase >= 1.0) v.phase -= 1.0;
                s = (v.phase < v.duty) ? 1.0 : -1.0;
            }
            sample += s * v.volume * env;
            v.elapsed += dt;
        }

        out[i] = static_cast<float>(std::clamp(sample, -0.85, 0.85));
    }
}
