// ============================================================================
//  Audio.cpp - Sintese dos efeitos + reproducao com miniaudio
// ============================================================================
#include "Audio.h"
#include "Common.h"
#include <vector>
#include <cstdio>

#ifndef NO_AUDIO
#define MINIAUDIO_IMPLEMENTATION
#define MA_NO_ENCODING
#define MA_NO_FLAC
#include "miniaudio.h"
#endif

namespace Audio {

static bool ok = false;
static bool muted = false;
static float crowdLevel = 0.06f;
static float vol[NUM_VOL] = { 1.0f, 1.0f, 1.0f };   // geral, efeitos, torcida
static bool isCrowd(SoundId id) { return id == SND_CHEER || id == SND_CROWD_LOOP; }
static float sampleRate = 44100.0f;
static std::vector<float> buffers[NUM_SND];

struct Delayed { SoundId id; float t, vol, pitch; };
static std::vector<Delayed> delayed;

// ---------------------------------------------------------------------------
// SINTESE
// ---------------------------------------------------------------------------
struct Synth {
    std::vector<float> s;
    float sr;
    Synth(float seconds, float rate) : s((size_t)(seconds * rate), 0.0f), sr(rate) {}
    float t(size_t i) const { return i / sr; }
    void normalize(float peak) {
        float m = 1e-6f;
        for (float v : s) m = std::max(m, std::fabs(v));
        for (float& v : s) v = v / m * peak;
    }
};

static float noise() { return randf(-1, 1); }

// Batida grave com queda de frequencia (som de impacto)
static void addThump(Synth& sy, float f0, float f1, float decay, float amp, float start = 0) {
    float phase = 0;
    for (size_t i = (size_t)(start * sy.sr); i < sy.s.size(); ++i) {
        float tt = sy.t(i) - start;
        float f = f1 + (f0 - f1) * std::exp(-tt * 25.0f);
        phase += 2 * PI * f / sy.sr;
        sy.s[i] += std::sin(phase) * std::exp(-tt * decay) * amp;
    }
}
// Ruido filtrado (passa-baixa de 1 polo) com envelope exponencial
static void addNoise(Synth& sy, float lp, float decay, float amp, float start = 0, bool highpass = false) {
    float y = 0;
    for (size_t i = (size_t)(start * sy.sr); i < sy.s.size(); ++i) {
        float tt = sy.t(i) - start;
        float x = noise();
        y += lp * (x - y);
        float v = highpass ? (x - y) : y;
        sy.s[i] += v * std::exp(-tt * decay) * amp;
    }
}
static void addTone(Synth& sy, float f, float decay, float amp, float start = 0) {
    for (size_t i = (size_t)(start * sy.sr); i < sy.s.size(); ++i) {
        float tt = sy.t(i) - start;
        sy.s[i] += std::sin(2 * PI * f * tt) * std::exp(-tt * decay) * amp;
    }
}

// Passa-faixa de 2 polos (biquad RBJ): usado como formante de vogal
struct BandPass {
    float b0, b2, a1, a2, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    BandPass(float f, float q, float sr) {
        float w = 2 * PI * f / sr, al = std::sin(w) / (2 * q), a0 = 1 + al;
        b0 = al / a0; b2 = -al / a0; a1 = -2 * std::cos(w) / a0; a2 = (1 - al) / a0;
    }
    float run(float x) {
        float y = b0 * x + b2 * x2 - a1 * y1 - a2 * y2;
        x2 = x1; x1 = x; y2 = y1; y1 = y;
        return y;
    }
};

// Uma pessoa da plateia: pulso vocal (dente de serra) + sopro passando por
// dois formantes de vogal. Falando: silabas curtas com pausas. Gritando:
// vogal sustentada que sobe de tom, com vibrato.
static void addVoice(Synth& sy, float f0, float f1, float f2, float start, float dur, float amp, bool shout) {
    BandPass F1(f1, 5, sy.sr), F2(f2, 7, sy.sr);
    const float smooth = 1 - std::exp(-1.0f / (0.03f * sy.sr));
    float phase = randf(0, 1), env = 0, target = 0, nextSyl = start + randf(0, 0.3f), pitch = 1;
    float vib = randf(0, 2 * PI);
    size_t i0 = (size_t)(start * sy.sr), i1 = std::min(sy.s.size(), (size_t)((start + dur) * sy.sr));
    for (size_t i = i0; i < i1; ++i) {
        float tt = sy.t(i), local = tt - start;
        if (shout) {
            target = clampf(local / 0.15f, 0, 1) * clampf((dur - local) / 0.8f, 0, 1);
            pitch = 1 + 0.18f * clampf(local / 0.5f, 0, 1) + 0.035f * std::sin(2 * PI * 5.5f * local + vib);
        } else if (tt >= nextSyl) {
            target = chance(0.65f) ? randf(0.35f, 1.0f) : 0.0f;
            nextSyl = tt + randf(0.12f, 0.35f);
            pitch = randf(0.9f, 1.12f);
        }
        env += (target - env) * smooth;
        phase += f0 * pitch / sy.sr;
        if (phase >= 1) phase -= 1;
        float src = (2 * phase - 1) * 0.75f + noise() * 0.25f;
        sy.s[i] += (F1.run(src) + 0.5f * F2.run(src)) * env * amp;
    }
}

// Palmas: estalos curtos de ruido na faixa de 1-3 kHz
static void addClaps(Synth& sy, float start, float dur, float perSecond, float amp, bool fadeOut) {
    int n = (int)(dur * perSecond);
    for (int k = 0; k < n; ++k) {
        float t0 = start + randf(0, dur);
        BandPass bp(randf(1100, 2600), 1.4f, sy.sr);
        float a = amp * randf(0.4f, 1.0f) * (fadeOut ? clampf((start + dur - t0) / (dur * 0.6f), 0, 1) : 1.0f);
        size_t i0 = (size_t)(t0 * sy.sr), i1 = std::min(sy.s.size(), i0 + (size_t)(0.03f * sy.sr));
        for (size_t i = i0; i < i1; ++i) sy.s[i] += bp.run(noise()) * std::exp(-(sy.t(i) - t0) * 220) * a;
    }
}

static std::vector<float> synth(SoundId id, float sr) {
    switch (id) {
    case SND_PUNCH_HEAD: { Synth s(0.28f, sr); addThump(s, 140, 48, 16, 1.0f); addNoise(s, 0.18f, 55, 0.9f); addNoise(s, 0.5f, 140, 0.5f, 0, true); s.normalize(0.95f); return s.s; }
    case SND_PUNCH_BODY: { Synth s(0.32f, sr); addThump(s, 90, 34, 11, 1.0f); addNoise(s, 0.07f, 28, 1.0f); s.normalize(0.95f); return s.s; }
    case SND_BLOCK:      { Synth s(0.18f, sr); addThump(s, 220, 120, 35, 0.6f); addNoise(s, 0.3f, 50, 0.8f); s.normalize(0.7f); return s.s; }
    case SND_PARRY:      { Synth s(0.45f, sr); addTone(s, 1180, 11, 0.4f); addTone(s, 1790, 14, 0.3f); addThump(s, 220, 120, 35, 0.6f); addNoise(s, 0.3f, 60, 0.6f); s.normalize(0.8f); return s.s; }
    case SND_WHOOSH: {
        Synth s(0.22f, sr); float y = 0;
        for (size_t i = 0; i < s.s.size(); ++i) {
            float u = s.t(i) / 0.22f;
            float lp = 0.03f + 0.25f * std::sin(PI * u);
            y += lp * (noise() - y);
            float env = std::pow(std::sin(PI * u), 2.0f);
            s.s[i] = y * env;
        }
        s.normalize(0.45f); return s.s;
    }
    case SND_BELL: {
        Synth s(2.2f, sr);
        const float base = 640, ratio[4] = { 1.0f, 2.76f, 5.40f, 8.93f }, amp[4] = { 1.0f, 0.6f, 0.35f, 0.2f };
        for (int k = 0; k < 4; ++k) addTone(s, base * ratio[k], 1.3f + k * 0.9f, amp[k]);
        addNoise(s, 0.6f, 80, 0.4f, 0, true);
        s.normalize(0.85f); return s.s;
    }
    case SND_CHEER: {   // "ÔÔÔ!" da plateia + aplausos
        const float len = 2.6f; Synth s(len, sr);
        for (int v = 0; v < 34; ++v) {
            float st = randf(0, 0.35f);
            addVoice(s, randf(150, 330), randf(450, 800), randf(900, 1400), st, len - st, randf(0.6f, 1.0f), true);
        }
        addClaps(s, 0.1f, 2.4f, 28, 0.5f, true);
        s.normalize(0.6f); return s.s;
    }
    case SND_CROWD_LOOP: {   // murmurio: varias conversas ao mesmo tempo
        const float len = 8.0f; Synth s(len, sr);
        for (int v = 0; v < 28; ++v)
            addVoice(s, randf(95, 230), randf(350, 750), randf(1000, 2200), 0, len, randf(0.5f, 1.0f), false);
        float y = 0;
        for (size_t i = 0; i < s.s.size(); ++i) { y += 0.01f * (noise() - y); s.s[i] += y * 0.6f; }   // rumor grave do ginasio
        addClaps(s, 0, len, 1.5f, 0.25f, false);
        // costura do loop: cruza o final com o inicio
        size_t fade = (size_t)(0.5f * sr), n = s.s.size();
        for (size_t i = 0; i < fade; ++i) {
            float a = i / (float)fade;
            s.s[i] = s.s[i] * a + s.s[n - fade + i] * (1 - a);
        }
        s.s.resize(n - fade);
        s.normalize(0.5f); return s.s;
    }
    case SND_KO:    { Synth s(1.6f, sr); addThump(s, 120, 38, 3.5f, 1.0f); addNoise(s, 0.05f, 4, 0.7f); s.normalize(0.95f); return s.s; }
    case SND_UI:    {
        Synth s(0.07f, sr);
        for (size_t i = 0; i < s.s.size(); ++i) { float tt = s.t(i); s.s[i] = (std::fmod(tt * 880, 1.0f) < 0.5f ? 0.3f : -0.3f) * std::exp(-tt * 40); }
        return s.s;
    }
    case SND_COUNT: { Synth s(0.14f, sr); addTone(s, 420, 38, 0.8f); addNoise(s, 0.5f, 200, 0.4f); s.normalize(0.7f); return s.s; }
    case SND_BAG: {
        Synth s(0.45f, sr); addThump(s, 95, 40, 10, 1.0f); addNoise(s, 0.08f, 25, 0.9f);
        for (int k = 0; k < 5; ++k) addTone(s, randf(2800, 5200), 14, 0.06f, 0.03f + k * 0.015f);  // corrente
        s.normalize(0.9f); return s.s;
    }
    case SND_MITT:  { Synth s(0.14f, sr); addNoise(s, 0.6f, 90, 1.0f, 0, true); addThump(s, 320, 180, 45, 0.7f); s.normalize(0.85f); return s.s; }
    case SND_HEART: { Synth s(0.55f, sr); addThump(s, 70, 45, 18, 1.0f); addThump(s, 65, 42, 20, 0.7f, 0.18f); s.normalize(0.8f); return s.s; }
    case SND_STEP:  { Synth s(0.09f, sr); addThump(s, 110, 70, 40, 0.8f); addNoise(s, 0.2f, 70, 0.4f); s.normalize(0.5f); return s.s; }
    default: return std::vector<float>(10, 0.0f);
    }
}

#ifndef NO_AUDIO
// ---------------------------------------------------------------------------
// REPRODUCAO (pool de vozes para tocar varios sons simultaneos)
// ---------------------------------------------------------------------------
static ma_engine engine;
struct Voice { ma_audio_buffer_ref ref; ma_sound sound; bool inUse = false; };
static const int MAX_VOICES = 32;
static Voice voices[MAX_VOICES];
static Voice loopVoice;

static bool startVoice(Voice& v, SoundId id, float vol, float pitch, bool loop) {
    if (v.inUse) { ma_sound_uninit(&v.sound); ma_audio_buffer_ref_uninit(&v.ref); v.inUse = false; }
    const std::vector<float>& b = buffers[id];
    if (ma_audio_buffer_ref_init(ma_format_f32, 1, b.data(), b.size(), &v.ref) != MA_SUCCESS) return false;
    v.ref.sampleRate = (ma_uint32)sampleRate;
    if (ma_sound_init_from_data_source(&engine, &v.ref, MA_SOUND_FLAG_NO_SPATIALIZATION, nullptr, &v.sound) != MA_SUCCESS) {
        ma_audio_buffer_ref_uninit(&v.ref);
        return false;
    }
    v.inUse = true;
    ma_sound_set_volume(&v.sound, vol);
    ma_sound_set_pitch(&v.sound, pitch);
    ma_sound_set_looping(&v.sound, loop ? MA_TRUE : MA_FALSE);
    ma_sound_start(&v.sound);
    return true;
}
#endif

// Gravacoes reais da torcida (opcionais): se o arquivo existir, substitui o
// som sintetizado. Decodifica para mono float na taxa do dispositivo.
static bool loadRecording(SoundId id, const char* path, float startSeconds, float maxSeconds, float peak, bool loop) {
    ma_decoder_config cfg = ma_decoder_config_init(ma_format_f32, 1, (ma_uint32)sampleRate);
    ma_uint64 frames = 0;
    void* data = nullptr;
    if (ma_decode_file(path, &cfg, &frames, &data) != MA_SUCCESS || frames == 0) return false;
    const float* p = (const float*)data;
    size_t first = std::min<size_t>((size_t)frames - 1, (size_t)(startSeconds * sampleRate));
    size_t n = std::min<size_t>((size_t)frames - first, (size_t)(maxSeconds * sampleRate));
    std::vector<float> s(p + first, p + first + n);
    ma_free(data, nullptr);
    if (loop) {   // costura do loop: cruza o final com o inicio
        size_t fade = std::min(n / 4, (size_t)(0.5f * sampleRate));
        for (size_t i = 0; i < fade; ++i) {
            float a = i / (float)fade;
            s[i] = s[i] * a + s[n - fade + i] * (1 - a);
        }
        s.resize(n - fade);
    } else {      // corta com fade-out
        size_t fade = std::min(n / 3, (size_t)(1.0f * sampleRate));
        for (size_t i = 0; i < fade; ++i) s[n - fade + i] *= 1 - i / (float)fade;
    }
    float m = 1e-6f;
    for (float v : s) m = std::max(m, std::fabs(v));
    for (float& v : s) v = v / m * peak;
    buffers[id].swap(s);
    std::printf("[audio] gravacao carregada: %s\n", path);
    return true;
}

bool init() {
#ifndef NO_AUDIO
    if (ma_engine_init(nullptr, &engine) != MA_SUCCESS) {
        std::printf("[audio] nenhum dispositivo de audio - jogo sem som\n");
        return false;
    }
    sampleRate = (float)ma_engine_get_sample_rate(&engine);
    for (int i = 0; i < NUM_SND; ++i) buffers[i] = synth((SoundId)i, sampleRate);
    // Trechos escolhidos: o miolo constante do ambiente e o pico da comemoracao
    loadRecording(SND_CROWD_LOOP, "assets/sons/torcida_ambiente.mp3", 14.5f, 15.0f, 0.9f, true);
    loadRecording(SND_CHEER, "assets/sons/torcida_comemoracao.mp3", 4.6f, 6.0f, 0.95f, false);
    ok = true;
    ma_engine_set_volume(&engine, vol[VOL_GERAL]);
    startVoice(loopVoice, SND_CROWD_LOOP, crowdLevel * vol[VOL_TORCIDA], 1.0f, true);
    std::printf("[audio] miniaudio iniciado (%d Hz), %d efeitos sintetizados\n", (int)sampleRate, NUM_SND);
    return true;
#else
    return false;
#endif
}

void shutdown() {
#ifndef NO_AUDIO
    if (!ok) return;
    for (auto& v : voices) if (v.inUse) { ma_sound_uninit(&v.sound); ma_audio_buffer_ref_uninit(&v.ref); }
    if (loopVoice.inUse) { ma_sound_uninit(&loopVoice.sound); ma_audio_buffer_ref_uninit(&loopVoice.ref); }
    ma_engine_uninit(&engine);
    ok = false;
#endif
}

void play(SoundId id, float volume, float pitch) {
#ifndef NO_AUDIO
    if (!ok || muted) return;
    volume *= vol[isCrowd(id) ? VOL_TORCIDA : VOL_EFEITOS];
    if (volume <= 0.001f) return;
    for (auto& v : voices) {
        if (!v.inUse || !ma_sound_is_playing(&v.sound)) {
            startVoice(v, id, volume, pitch, false);
            return;
        }
    }
#else
    (void)id; (void)volume; (void)pitch;
#endif
}

void playDelayed(SoundId id, float delay, float volume, float pitch) {
    delayed.push_back({ id, delay, volume, pitch });
}

void update(float dt) {
    for (size_t i = 0; i < delayed.size();) {
        delayed[i].t -= dt;
        if (delayed[i].t <= 0) { play(delayed[i].id, delayed[i].vol, delayed[i].pitch); delayed.erase(delayed.begin() + i); }
        else ++i;
    }
#ifndef NO_AUDIO
    if (ok && loopVoice.inUse) ma_sound_set_volume(&loopVoice.sound, muted ? 0.0f : crowdLevel * vol[VOL_TORCIDA]);
#endif
}

void setCrowdLevel(float level) { crowdLevel = clampf(level, 0, 1); }
void setVolume(VolumeChannel ch, float v) {
    vol[ch] = clampf(v, 0, 1);
#ifndef NO_AUDIO
    if (ok && ch == VOL_GERAL) ma_engine_set_volume(&engine, vol[ch]);
#endif
}
float volume(VolumeChannel ch) { return vol[ch]; }
void toggleMute() { muted = !muted; }
bool isMuted() { return muted; }
bool available() { return ok; }

} // namespace Audio
