// ============================================================================
//  Audio.cpp - Sintese procedural de efeitos sonoros e mixer via miniaudio
// ============================================================================
#include "Audio.h"
#include "Common.h"
#include <cstdio>
#include <vector>

#ifndef NO_AUDIO
#define MINIAUDIO_IMPLEMENTATION
#define MA_NO_ENCODING
#define MA_NO_FLAC
#include "miniaudio.h"
#endif

namespace Audio {

namespace {

bool engineInitialized = false;
bool audioMuted = false;
float ambientCrowdLevel = 0.06f;
float channelVolumes[NUM_VOL] = { 1.0f, 1.0f, 1.0f }; // geral, efeitos, torcida
float deviceSampleRate = 44100.0f;
std::vector<float> soundBuffers[NUM_SND];

struct ScheduledSound {
    SoundId id;
    float remainingDelay;
    float volume;
    float pitch;
};
std::vector<ScheduledSound> scheduledSounds;

bool isCrowdChannelSound(SoundId id) {
    return id == SND_CHEER || id == SND_CROWD_LOOP;
}

float whiteNoiseSample() {
    return randf(-1.0f, 1.0f);
}

void normalizePeakAmplitude(std::vector<float>& samples, float targetPeak) {
    float maxAbs = 1e-6f;
    for (float sample : samples) {
        maxAbs = std::max(maxAbs, std::fabs(sample));
    }
    const float scale = targetPeak / maxAbs;
    for (float& sample : samples) {
        sample *= scale;
    }
}

void crossfadeSeamlessLoop(std::vector<float>& samples, size_t fadeSamples) {
    const size_t total = samples.size();
    if (fadeSamples == 0 || total <= fadeSamples) return;

    for (size_t i = 0; i < fadeSamples; ++i) {
        const float blend = i / static_cast<float>(fadeSamples);
        samples[i] = samples[i] * blend + samples[total - fadeSamples + i] * (1.0f - blend);
    }
    samples.resize(total - fadeSamples);
}

// ---------------------------------------------------------------------------
// Utilitarios de sintese procedural
// ---------------------------------------------------------------------------
struct SynthBuffer {
    std::vector<float> samples;
    float rate;

    SynthBuffer(float durationSec, float sampleRate)
        : samples(static_cast<size_t>(durationSec * sampleRate), 0.0f), rate(sampleRate) {}

    float timeAt(size_t sampleIndex) const { return sampleIndex / rate; }
    void normalize(float targetPeak) { normalizePeakAmplitude(samples, targetPeak); }
};

void addFrequencySweepThump(SynthBuffer& buf, float startFreq, float endFreq, float decayRate, float amplitude, float startTime = 0.0f) {
    float phase = 0.0f;
    const size_t firstSample = static_cast<size_t>(startTime * buf.rate);
    for (size_t i = firstSample; i < buf.samples.size(); ++i) {
        const float elapsed = buf.timeAt(i) - startTime;
        const float freq = endFreq + (startFreq - endFreq) * std::exp(-elapsed * 25.0f);
        phase += 2.0f * PI * freq / buf.rate;
        buf.samples[i] += std::sin(phase) * std::exp(-elapsed * decayRate) * amplitude;
    }
}

void addFilteredNoiseBurst(SynthBuffer& buf, float lowpassCoeff, float decayRate, float amplitude,
                           float startTime = 0.0f, bool useHighpass = false) {
    float lowpassState = 0.0f;
    const size_t firstSample = static_cast<size_t>(startTime * buf.rate);
    for (size_t i = firstSample; i < buf.samples.size(); ++i) {
        const float elapsed = buf.timeAt(i) - startTime;
        const float raw = whiteNoiseSample();
        lowpassState += lowpassCoeff * (raw - lowpassState);
        const float filtered = useHighpass ? (raw - lowpassState) : lowpassState;
        buf.samples[i] += filtered * std::exp(-elapsed * decayRate) * amplitude;
    }
}

void addDampedSineTone(SynthBuffer& buf, float freq, float decayRate, float amplitude, float startTime = 0.0f) {
    const size_t firstSample = static_cast<size_t>(startTime * buf.rate);
    for (size_t i = firstSample; i < buf.samples.size(); ++i) {
        const float elapsed = buf.timeAt(i) - startTime;
        buf.samples[i] += std::sin(2.0f * PI * freq * elapsed) * std::exp(-elapsed * decayRate) * amplitude;
    }
}

struct BiquadBandPass {
    float b0, b2, a1, a2;
    float x1 = 0.0f, x2 = 0.0f, y1 = 0.0f, y2 = 0.0f;

    BiquadBandPass(float centerFreq, float qFactor, float sampleRate) {
        const float omega = 2.0f * PI * centerFreq / sampleRate;
        const float alpha = std::sin(omega) / (2.0f * qFactor);
        const float a0 = 1.0f + alpha;
        b0 =  alpha / a0;
        b2 = -alpha / a0;
        a1 = -2.0f * std::cos(omega) / a0;
        a2 = (1.0f - alpha) / a0;
    }

    float process(float input) {
        const float output = b0 * input + b2 * x2 - a1 * y1 - a2 * y2;
        x2 = x1; x1 = input;
        y2 = y1; y1 = output;
        return output;
    }
};

void addCrowdVoice(SynthBuffer& buf, float fundamentalFreq, float formant1Freq, float formant2Freq,
                   float startTime, float duration, float amplitude, bool isShout) {
    BiquadBandPass formant1(formant1Freq, 5.0f, buf.rate);
    BiquadBandPass formant2(formant2Freq, 7.0f, buf.rate);
    const float envSmoothing = 1.0f - std::exp(-1.0f / (0.03f * buf.rate));

    float phase = randf(0.0f, 1.0f);
    float envelope = 0.0f;
    float targetEnv = 0.0f;
    float nextSyllableTime = startTime + randf(0.0f, 0.3f);
    float pitchMult = 1.0f;
    const float vibratoPhase = randf(0.0f, 2.0f * PI);

    const size_t startIdx = static_cast<size_t>(startTime * buf.rate);
    const size_t endIdx = std::min(buf.samples.size(), static_cast<size_t>((startTime + duration) * buf.rate));
    for (size_t i = startIdx; i < endIdx; ++i) {
        const float absTime = buf.timeAt(i);
        const float localTime = absTime - startTime;
        if (isShout) {
            targetEnv = clampf(localTime / 0.15f, 0.0f, 1.0f) * clampf((duration - localTime) / 0.8f, 0.0f, 1.0f);
            pitchMult = 1.0f + 0.18f * clampf(localTime / 0.5f, 0.0f, 1.0f) +
                        0.035f * std::sin(2.0f * PI * 5.5f * localTime + vibratoPhase);
        } else if (absTime >= nextSyllableTime) {
            targetEnv = chance(0.65f) ? randf(0.35f, 1.0f) : 0.0f;
            nextSyllableTime = absTime + randf(0.12f, 0.35f);
            pitchMult = randf(0.90f, 1.12f);
        }

        envelope += (targetEnv - envelope) * envSmoothing;
        phase += fundamentalFreq * pitchMult / buf.rate;
        if (phase >= 1.0f) phase -= 1.0f;

        const float glottalSource = (2.0f * phase - 1.0f) * 0.75f + whiteNoiseSample() * 0.25f;
        buf.samples[i] += (formant1.process(glottalSource) + 0.5f * formant2.process(glottalSource)) * envelope * amplitude;
    }
}

void addCrowdClaps(SynthBuffer& buf, float startTime, float duration, float clapsPerSec, float amplitude, bool fadeOut) {
    const int clapCount = static_cast<int>(duration * clapsPerSec);
    for (int k = 0; k < clapCount; ++k) {
        const float clapStart = startTime + randf(0.0f, duration);
        BiquadBandPass filter(randf(1100.0f, 2600.0f), 1.4f, buf.rate);
        const float fadeFactor = fadeOut ? clampf((startTime + duration - clapStart) / (duration * 0.6f), 0.0f, 1.0f) : 1.0f;
        const float clapAmp = amplitude * randf(0.4f, 1.0f) * fadeFactor;

        const size_t startIdx = static_cast<size_t>(clapStart * buf.rate);
        const size_t endIdx = std::min(buf.samples.size(), startIdx + static_cast<size_t>(0.03f * buf.rate));
        for (size_t i = startIdx; i < endIdx; ++i) {
            buf.samples[i] += filter.process(whiteNoiseSample()) * std::exp(-(buf.timeAt(i) - clapStart) * 220.0f) * clapAmp;
        }
    }
}

std::vector<float> synthesizeSoundEffect(SoundId id, float sampleRate) {
    switch (id) {
        case SND_PUNCH_HEAD: {
            SynthBuffer buf(0.28f, sampleRate);
            addFrequencySweepThump(buf, 140, 48, 16, 1.0f);
            addFilteredNoiseBurst(buf, 0.18f, 55, 0.9f);
            addFilteredNoiseBurst(buf, 0.50f, 140, 0.5f, 0.0f, true);
            buf.normalize(0.95f);
            return buf.samples;
        }
        case SND_PUNCH_BODY: {
            SynthBuffer buf(0.32f, sampleRate);
            addFrequencySweepThump(buf, 90, 34, 11, 1.0f);
            addFilteredNoiseBurst(buf, 0.07f, 28, 1.0f);
            buf.normalize(0.95f);
            return buf.samples;
        }
        case SND_BLOCK: {
            SynthBuffer buf(0.18f, sampleRate);
            addFrequencySweepThump(buf, 220, 120, 35, 0.6f);
            addFilteredNoiseBurst(buf, 0.30f, 50, 0.8f);
            buf.normalize(0.70f);
            return buf.samples;
        }
        case SND_PARRY: {
            SynthBuffer buf(0.45f, sampleRate);
            addDampedSineTone(buf, 1180, 11, 0.4f);
            addDampedSineTone(buf, 1790, 14, 0.3f);
            addFrequencySweepThump(buf, 220, 120, 35, 0.6f);
            addFilteredNoiseBurst(buf, 0.30f, 60, 0.6f);
            buf.normalize(0.80f);
            return buf.samples;
        }
        case SND_WHOOSH: {
            SynthBuffer buf(0.22f, sampleRate);
            float filterState = 0.0f;
            for (size_t i = 0; i < buf.samples.size(); ++i) {
                const float normT = buf.timeAt(i) / 0.22f;
                const float cutoff = 0.03f + 0.25f * std::sin(PI * normT);
                filterState += cutoff * (whiteNoiseSample() - filterState);
                const float env = std::sin(PI * normT);
                buf.samples[i] = filterState * (env * env);
            }
            buf.normalize(0.45f);
            return buf.samples;
        }
        case SND_BELL: {
            SynthBuffer buf(2.2f, sampleRate);
            constexpr float BASE_FREQ = 640.0f;
            static constexpr float HARMONICS[4] = { 1.0f, 2.76f, 5.40f, 8.93f };
            static constexpr float AMPS[4]      = { 1.0f, 0.60f, 0.35f, 0.20f };
            for (int k = 0; k < 4; ++k) addDampedSineTone(buf, BASE_FREQ * HARMONICS[k], 1.3f + k * 0.9f, AMPS[k]);
            addFilteredNoiseBurst(buf, 0.60f, 80, 0.4f, 0.0f, true);
            buf.normalize(0.85f);
            return buf.samples;
        }
        case SND_CHEER: {
            constexpr float DURATION = 2.6f;
            SynthBuffer buf(DURATION, sampleRate);
            for (int v = 0; v < 34; ++v) {
                const float startOffset = randf(0.0f, 0.35f);
                addCrowdVoice(buf, randf(150, 330), randf(450, 800), randf(900, 1400), startOffset, DURATION - startOffset, randf(0.6f, 1.0f), true);
            }
            addCrowdClaps(buf, 0.1f, 2.4f, 28.0f, 0.5f, true);
            buf.normalize(0.60f);
            return buf.samples;
        }
        case SND_CROWD_LOOP: {
            constexpr float DURATION = 8.0f;
            SynthBuffer buf(DURATION, sampleRate);
            for (int v = 0; v < 28; ++v) {
                addCrowdVoice(buf, randf(95, 230), randf(350, 750), randf(1000, 2200), 0.0f, DURATION, randf(0.5f, 1.0f), false);
            }
            float rumbleState = 0.0f;
            for (float& sample : buf.samples) {
                rumbleState += 0.01f * (whiteNoiseSample() - rumbleState);
                sample += rumbleState * 0.6f;
            }
            addCrowdClaps(buf, 0.0f, DURATION, 1.5f, 0.25f, false);
            crossfadeSeamlessLoop(buf.samples, static_cast<size_t>(0.5f * sampleRate));
            buf.normalize(0.50f);
            return buf.samples;
        }
        case SND_KO: {
            SynthBuffer buf(1.6f, sampleRate);
            addFrequencySweepThump(buf, 120, 38, 3.5f, 1.0f);
            addFilteredNoiseBurst(buf, 0.05f, 4, 0.7f);
            buf.normalize(0.95f);
            return buf.samples;
        }
        case SND_UI: {
            SynthBuffer buf(0.07f, sampleRate);
            for (size_t i = 0; i < buf.samples.size(); ++i) {
                const float t = buf.timeAt(i);
                buf.samples[i] = (std::fmod(t * 880.0f, 1.0f) < 0.5f ? 0.3f : -0.3f) * std::exp(-t * 40.0f);
            }
            return buf.samples;
        }
        case SND_COUNT: {
            SynthBuffer buf(0.14f, sampleRate);
            addDampedSineTone(buf, 420, 38, 0.8f);
            addFilteredNoiseBurst(buf, 0.5f, 200, 0.4f);
            buf.normalize(0.70f);
            return buf.samples;
        }
        case SND_BAG: {
            SynthBuffer buf(0.45f, sampleRate);
            addFrequencySweepThump(buf, 95, 40, 10, 1.0f);
            addFilteredNoiseBurst(buf, 0.08f, 25, 0.9f);
            for (int k = 0; k < 5; ++k) addDampedSineTone(buf, randf(2800, 5200), 14, 0.06f, 0.03f + k * 0.015f);
            buf.normalize(0.90f);
            return buf.samples;
        }
        case SND_MITT: {
            SynthBuffer buf(0.14f, sampleRate);
            addFilteredNoiseBurst(buf, 0.6f, 90, 1.0f, 0.0f, true);
            addFrequencySweepThump(buf, 320, 180, 45, 0.7f);
            buf.normalize(0.85f);
            return buf.samples;
        }
        case SND_HEART: {
            SynthBuffer buf(0.55f, sampleRate);
            addFrequencySweepThump(buf, 70, 45, 18, 1.0f);
            addFrequencySweepThump(buf, 65, 42, 20, 0.7f, 0.18f);
            buf.normalize(0.80f);
            return buf.samples;
        }
        case SND_STEP: {
            SynthBuffer buf(0.09f, sampleRate);
            addFrequencySweepThump(buf, 110, 70, 40, 0.8f);
            addFilteredNoiseBurst(buf, 0.2f, 70, 0.4f);
            buf.normalize(0.50f);
            return buf.samples;
        }
        default:
            return std::vector<float>(10, 0.0f);
    }
}

#ifndef NO_AUDIO
ma_engine audioEngine;
struct AudioVoice {
    ma_audio_buffer_ref bufferRef;
    ma_sound sound;
    bool inUse = false;
};
constexpr int MAX_CONCURRENT_VOICES = 32;
AudioVoice voicePool[MAX_CONCURRENT_VOICES];
AudioVoice ambientLoopVoice;

void releaseVoice(AudioVoice& voice) {
    if (!voice.inUse) return;
    ma_sound_uninit(&voice.sound);
    ma_audio_buffer_ref_uninit(&voice.bufferRef);
    voice.inUse = false;
}

bool startAudioVoice(AudioVoice& voice, SoundId id, float volume, float pitch, bool looping) {
    releaseVoice(voice);
    const std::vector<float>& pcm = soundBuffers[id];
    if (ma_audio_buffer_ref_init(ma_format_f32, 1, pcm.data(), pcm.size(), &voice.bufferRef) != MA_SUCCESS) {
        return false;
    }
    voice.bufferRef.sampleRate = static_cast<ma_uint32>(deviceSampleRate);

    if (ma_sound_init_from_data_source(&audioEngine, &voice.bufferRef, MA_SOUND_FLAG_NO_SPATIALIZATION, nullptr, &voice.sound) != MA_SUCCESS) {
        ma_audio_buffer_ref_uninit(&voice.bufferRef);
        return false;
    }
    voice.inUse = true;
    ma_sound_set_volume(&voice.sound, volume);
    ma_sound_set_pitch(&voice.sound, pitch);
    ma_sound_set_looping(&voice.sound, looping ? MA_TRUE : MA_FALSE);
    ma_sound_start(&voice.sound);
    return true;
}

bool loadOptionalRecording(SoundId id, const char* filePath, float startSeconds, float maxSeconds, float targetPeak, bool isLoop) {
    ma_decoder_config decodeCfg = ma_decoder_config_init(ma_format_f32, 1, static_cast<ma_uint32>(deviceSampleRate));
    ma_uint64 totalFrames = 0;
    void* decodedData = nullptr;
    if (ma_decode_file(filePath, &decodeCfg, &totalFrames, &decodedData) != MA_SUCCESS || totalFrames == 0) {
        return false;
    }

    const float* rawPcm = static_cast<const float*>(decodedData);
    const size_t firstFrame = std::min<size_t>(static_cast<size_t>(totalFrames) - 1, static_cast<size_t>(startSeconds * deviceSampleRate));
    const size_t sampleCount = std::min<size_t>(static_cast<size_t>(totalFrames) - firstFrame, static_cast<size_t>(maxSeconds * deviceSampleRate));
    std::vector<float> clip(rawPcm + firstFrame, rawPcm + firstFrame + sampleCount);
    ma_free(decodedData, nullptr);

    if (isLoop) {
        crossfadeSeamlessLoop(clip, std::min(sampleCount / 4, static_cast<size_t>(0.5f * deviceSampleRate)));
    } else {
        const size_t fadeOutLen = std::min(sampleCount / 3, static_cast<size_t>(1.0f * deviceSampleRate));
        for (size_t i = 0; i < fadeOutLen; ++i) {
            clip[sampleCount - fadeOutLen + i] *= 1.0f - (i / static_cast<float>(fadeOutLen));
        }
    }

    normalizePeakAmplitude(clip, targetPeak);
    soundBuffers[id].swap(clip);
    std::printf("[audio] gravacao carregada: %s\n", filePath);
    return true;
}
#endif

} // namespace

// ============================================================================
//  Interface publica de Audio
// ============================================================================
bool init() {
#ifndef NO_AUDIO
    if (ma_engine_init(nullptr, &audioEngine) != MA_SUCCESS) {
        std::printf("[audio] nenhum dispositivo de audio - jogo sem som\n");
        return false;
    }
    deviceSampleRate = static_cast<float>(ma_engine_get_sample_rate(&audioEngine));
    for (int i = 0; i < NUM_SND; ++i) {
        soundBuffers[i] = synthesizeSoundEffect(static_cast<SoundId>(i), deviceSampleRate);
    }
    loadOptionalRecording(SND_CROWD_LOOP, "assets/sons/torcida_ambiente.mp3", 14.5f, 15.0f, 0.90f, true);
    loadOptionalRecording(SND_CHEER, "assets/sons/torcida_comemoracao.mp3", 4.6f, 6.0f, 0.95f, false);

    engineInitialized = true;
    ma_engine_set_volume(&audioEngine, channelVolumes[VOL_GERAL]);
    startAudioVoice(ambientLoopVoice, SND_CROWD_LOOP, ambientCrowdLevel * channelVolumes[VOL_TORCIDA], 1.0f, true);
    std::printf("[audio] miniaudio iniciado (%d Hz), %d efeitos sintetizados\n", static_cast<int>(deviceSampleRate), NUM_SND);
    return true;
#else
    return false;
#endif
}

void shutdown() {
#ifndef NO_AUDIO
    if (!engineInitialized) return;
    for (AudioVoice& voice : voicePool) releaseVoice(voice);
    releaseVoice(ambientLoopVoice);
    ma_engine_uninit(&audioEngine);
    engineInitialized = false;
#endif
}

void play(SoundId id, float volume, float pitch) {
#ifndef NO_AUDIO
    if (!engineInitialized || audioMuted) return;
    volume *= channelVolumes[isCrowdChannelSound(id) ? VOL_TORCIDA : VOL_EFEITOS];
    if (volume <= 0.001f) return;

    for (AudioVoice& voice : voicePool) {
        if (!voice.inUse || !ma_sound_is_playing(&voice.sound)) {
            startAudioVoice(voice, id, volume, pitch, false);
            return;
        }
    }
#else
    (void)id; (void)volume; (void)pitch;
#endif
}

void playDelayed(SoundId id, float delay, float volume, float pitch) {
    scheduledSounds.push_back({ id, delay, volume, pitch });
}

void update(float dt) {
    for (size_t i = 0; i < scheduledSounds.size();) {
        scheduledSounds[i].remainingDelay -= dt;
        if (scheduledSounds[i].remainingDelay <= 0.0f) {
            play(scheduledSounds[i].id, scheduledSounds[i].volume, scheduledSounds[i].pitch);
            scheduledSounds.erase(scheduledSounds.begin() + i);
        } else {
            ++i;
        }
    }
#ifndef NO_AUDIO
    if (engineInitialized && ambientLoopVoice.inUse) {
        const float targetVol = audioMuted ? 0.0f : (ambientCrowdLevel * channelVolumes[VOL_TORCIDA]);
        ma_sound_set_volume(&ambientLoopVoice.sound, targetVol);
    }
#endif
}

void setCrowdLevel(float level) {
    ambientCrowdLevel = clampf(level, 0.0f, 1.0f);
}

void setVolume(VolumeChannel ch, float val) {
    channelVolumes[ch] = clampf(val, 0.0f, 1.0f);
#ifndef NO_AUDIO
    if (engineInitialized && ch == VOL_GERAL) {
        ma_engine_set_volume(&audioEngine, channelVolumes[ch]);
    }
#endif
}

float volume(VolumeChannel ch) { return channelVolumes[ch]; }
void toggleMute() { audioMuted = !audioMuted; }
bool isMuted() { return audioMuted; }
bool available() { return engineInitialized; }

} // namespace Audio
