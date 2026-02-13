/**
 * @file TrackerAudio.cpp
 * @brief Implementation of the real-time tracker audio engine.
 *
 * This file implements the three core layers of the audio engine:
 * - Sequencer: tick/row/order timing driven by ProTracker's CIA formula
 * - ChannelState: oscillator + ADSR envelope + effect processing
 * - Mixer: sums channels and writes to the SDL audio buffer
 *
 * The audio callback runs on SDL's audio thread at 44100 Hz. All data
 * access to Song must be protected by SDL_LockAudioDevice / Unlock.
 */

#include "engine/TrackerAudio.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <numbers>

// =============================================================================
// TrackerAudio — public interface
// =============================================================================

bool TrackerAudio::init() {
    SDL_AudioSpec want{}, have{};
    want.freq     = kSampleRate;
    want.format   = AUDIO_F32SYS;
    want.channels = 1;            // Mono output (ProTracker was mono per-channel)
    want.samples  = 1024;         // Buffer size: ~23ms latency at 44100 Hz
    want.callback = audioCallback;
    want.userdata = this;

    m_device = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
    if (m_device == 0) {
        return false;
    }

    // Start the audio device in unpaused state so the callback runs.
    // When not playing, the callback just outputs silence.
    SDL_PauseAudioDevice(m_device, 0);
    return true;
}

void TrackerAudio::shutdown() {
    if (m_device) {
        SDL_CloseAudioDevice(m_device);
        m_device = 0;
    }
}

void TrackerAudio::setSong(const tracker::Song* song) {
    m_sequencer.song  = song;
    m_sequencer.speed = song->speed;
    m_sequencer.bpm   = song->bpm;
}

void TrackerAudio::play() {
    SDL_LockAudioDevice(m_device);
    m_sequencer.playing   = true;
    m_sequencer.tick      = 0;
    m_sequencer.tickAccum = 0.0f;
    // Process the first row immediately so notes sound on play start.
    processRow();
    SDL_UnlockAudioDevice(m_device);
}

void TrackerAudio::stop() {
    SDL_LockAudioDevice(m_device);
    m_sequencer.playing = false;
    // Silence all channels by triggering release on active notes.
    for (auto& ch : m_channels) {
        if (ch.active) {
            ch.releaseNote();
        }
    }
    SDL_UnlockAudioDevice(m_device);
}

void TrackerAudio::setPosition(int orderPos, int row) {
    SDL_LockAudioDevice(m_device);
    m_sequencer.orderPos  = orderPos;
    m_sequencer.row       = row;
    m_sequencer.tick      = 0;
    m_sequencer.tickAccum = 0.0f;
    SDL_UnlockAudioDevice(m_device);
}

void TrackerAudio::previewNote(tracker::Note note, int instrumentIndex) {
    if (!m_sequencer.song) return;
    if (instrumentIndex < 1 || instrumentIndex > tracker::Instrument::kMaxInstruments) return;

    SDL_LockAudioDevice(m_device);
    const auto& inst = m_sequencer.song->instruments[instrumentIndex];
    int midi = note.toMidi();
    if (midi >= 0 && midi < 128) {
        float freq = tracker::kNoteFrequencies[midi];
        m_previewChannel.triggerNote(freq, inst);
    }
    SDL_UnlockAudioDevice(m_device);
}

void TrackerAudio::stopPreview() {
    SDL_LockAudioDevice(m_device);
    m_previewChannel.releaseNote();
    SDL_UnlockAudioDevice(m_device);
}

void TrackerAudio::lock() {
    SDL_LockAudioDevice(m_device);
}

void TrackerAudio::unlock() {
    SDL_UnlockAudioDevice(m_device);
}

// =============================================================================
// Audio callback
// =============================================================================

void TrackerAudio::audioCallback(void* userdata, Uint8* stream, int len) {
    auto* self = static_cast<TrackerAudio*>(userdata);
    auto* output = reinterpret_cast<float*>(stream);
    int frames = len / static_cast<int>(sizeof(float));

    // Zero the buffer first — we accumulate into it additively.
    std::memset(output, 0, static_cast<size_t>(len));
    self->renderAudio(output, frames);
}

void TrackerAudio::renderAudio(float* output, int frames) {
    for (int i = 0; i < frames; ++i) {
        // --- Sequencer: advance timing and trigger rows/effects ---
        if (m_sequencer.playing && m_sequencer.song) {
            if (m_sequencer.advanceSample()) {
                // A new tick occurred.
                if (m_sequencer.tick == 0) {
                    // New row: read pattern data and trigger notes.
                    processRow();
                }
                // Process per-tick effects on all channels.
                if (m_sequencer.song) {
                    int patIdx = m_sequencer.song->order[m_sequencer.orderPos];
                    const auto& pattern = m_sequencer.song->patterns[patIdx];
                    for (int ch = 0; ch < kChannels; ++ch) {
                        const auto& cell = pattern.at(m_sequencer.row, ch);
                        m_channels[ch].processEffect(cell.effect, m_sequencer.tick);
                    }
                }
            }
        }

        // --- Generate and mix channel samples ---
        float sample = 0.0f;
        for (auto& ch : m_channels) {
            if (ch.active) {
                sample += ch.generateSample();
            }
        }

        // Add the preview channel (separate from pattern playback).
        if (m_previewChannel.active) {
            sample += m_previewChannel.generateSample();
        }

        // Clamp the mixed output to prevent distortion.
        // With 4 channels + preview at max volume, the theoretical peak is 5.0.
        // Clamping to [-1, 1] is the ProTracker way (no compressor/limiter).
        output[i] = std::clamp(sample, -1.0f, 1.0f);
    }
}

void TrackerAudio::processRow() {
    if (!m_sequencer.song) return;

    int patIdx = m_sequencer.song->order[m_sequencer.orderPos];
    const auto& pattern = m_sequencer.song->patterns[patIdx];

    for (int ch = 0; ch < kChannels; ++ch) {
        const auto& cell = pattern.at(m_sequencer.row, ch);

        // --- Instrument change ---
        // If a non-zero instrument is specified, it determines the sound.
        // We store it but don't trigger a note — the note field does that.
        const tracker::Instrument* inst = nullptr;
        if (cell.instrument > 0 && cell.instrument <= tracker::Instrument::kMaxInstruments) {
            inst = &m_sequencer.song->instruments[cell.instrument];
        }

        // --- Note handling ---
        if (cell.note.isNoteOff()) {
            // "===" — release the current note, beginning the envelope release stage.
            m_channels[ch].releaseNote();
        } else if (cell.note.isNote()) {
            // A pitched note — trigger it on this channel.
            int midi = cell.note.toMidi();
            if (midi >= 0 && midi < 128) {
                float freq = tracker::kNoteFrequencies[midi];
                // If no instrument specified on this row, use a default.
                if (!inst) {
                    // Use a built-in default instrument so we always get sound.
                    static const tracker::Instrument defaultInst{};
                    inst = &defaultInst;
                }
                m_channels[ch].triggerNote(freq, *inst);
            }
        }

        // --- Volume change ---
        if (cell.volume <= 64) {
            m_channels[ch].volume = static_cast<float>(cell.volume) / 64.0f;
        }

        // --- Effect: SetSpeed / SetBPM ---
        // Handle speed/BPM changes at the sequencer level (not per-channel).
        if (cell.effect.type == tracker::EffectType::SetSpeed && cell.effect.param != 0) {
            if (cell.effect.param < 0x20) {
                m_sequencer.speed = cell.effect.param;
            } else {
                m_sequencer.bpm = cell.effect.param;
            }
        }
    }
}

// =============================================================================
// Sequencer
// =============================================================================

bool TrackerAudio::Sequencer::advanceSample() {
    tickAccum += 1.0f;
    float spt = samplesPerTick();
    if (tickAccum >= spt) {
        tickAccum -= spt;
        return advanceTick();
    }
    return false;
}

bool TrackerAudio::Sequencer::advanceTick() {
    // advanceTick is called AFTER the current tick has been processed.
    // We increment the tick counter and check if we've crossed a row boundary.
    tick++;
    if (tick >= speed) {
        // Row boundary: advance to the next row.
        tick = 0;
        row++;
        if (row >= tracker::Pattern::kRows) {
            // Pattern boundary: advance to the next entry in the song order.
            row = 0;
            orderPos++;
            if (song && orderPos >= song->orderLength) {
                // Song end: wrap back to the beginning.
                orderPos = 0;
            }
        }
        return true;  // New row reached — caller should call processRow().
    }
    return false;
}

// =============================================================================
// ChannelState — oscillator + ADSR + effects
// =============================================================================

float TrackerAudio::ChannelState::generateSample() {
    if (!active || envStage == EnvStage::Off) return 0.0f;

    float sample = 0.0f;

    // --- Oscillator: generate raw waveform sample based on current phase ---
    switch (waveform) {
        case tracker::Waveform::Sine:
            // Pure sine wave: the simplest waveform, contains only the fundamental.
            sample = std::sin(phase);
            break;

        case tracker::Waveform::Square:
            // Square wave: +1 for the first half of the cycle, -1 for the second.
            // Rich in odd harmonics (1st, 3rd, 5th, ...) — the classic chiptune sound.
            sample = (phase < std::numbers::pi_v<float>) ? 1.0f : -1.0f;
            break;

        case tracker::Waveform::Sawtooth:
            // Sawtooth wave: linear ramp from +1 to -1 over one cycle.
            // Contains all harmonics (both odd and even) — bright, buzzy tone.
            sample = 1.0f - (phase / std::numbers::pi_v<float>);
            break;

        case tracker::Waveform::Triangle: {
            // Triangle wave: linear ramp up then down, forming a triangle shape.
            // Contains only odd harmonics like square, but they're much weaker
            // (amplitude falls off as 1/n^2 vs 1/n for square) — softer sound.
            float t = phase / (2.0f * std::numbers::pi_v<float>);
            sample = 4.0f * std::abs(t - 0.5f) - 1.0f;
            break;
        }

        case tracker::Waveform::Noise: {
            // White noise via Linear Feedback Shift Register (LFSR).
            // The LFSR produces a pseudo-random bit sequence. We advance it
            // based on the oscillator frequency, so higher frequencies produce
            // "faster" noise (more state changes per second).
            //
            // LFSR polynomial: x^16 + x^14 + x^13 + x^11 + 1 (maximal-length).
            uint32_t bit = ((noiseLfsr >> 0) ^ (noiseLfsr >> 2)
                          ^ (noiseLfsr >> 3) ^ (noiseLfsr >> 5)) & 1;
            noiseLfsr = (noiseLfsr >> 1) | (bit << 15);
            // Map the LFSR's least significant bit to [-1, +1].
            sample = (noiseLfsr & 1) ? 1.0f : -1.0f;
            break;
        }

        default:
            break;
    }

    // --- Advance the ADSR envelope by one sample period ---
    advanceEnvelope();

    // --- Advance the oscillator phase ---
    // Phase wraps at 2*pi to prevent floating-point overflow over long playback.
    constexpr float twoPi = 2.0f * std::numbers::pi_v<float>;
    phase += twoPi * frequency / static_cast<float>(kSampleRate);
    if (phase >= twoPi) {
        phase -= twoPi;
    }

    // --- Apply envelope and volume ---
    return sample * envLevel * volume;
}

void TrackerAudio::ChannelState::triggerNote(float freq, const tracker::Instrument& inst) {
    active    = true;
    frequency = freq;
    baseFreq  = freq;
    phase     = 0.0f;   // Reset phase for a clean note onset (no click)
    waveform  = inst.waveform;
    volume    = inst.volume;
    envelope  = inst.envelope;

    // Start the ADSR at the Attack stage.
    envStage  = EnvStage::Attack;
    envLevel  = 0.0f;
    envTime   = 0.0f;

    // Reset effect state for the new note.
    vibratoPhase = 0.0f;
    arpTick      = 0;
}

void TrackerAudio::ChannelState::releaseNote() {
    if (envStage != EnvStage::Off) {
        envStage = EnvStage::Release;
        envTime  = 0.0f;
    }
}

void TrackerAudio::ChannelState::advanceEnvelope() {
    // Each call advances the envelope by one sample period: 1/44100 seconds.
    constexpr float dt = 1.0f / static_cast<float>(kSampleRate);

    switch (envStage) {
        case EnvStage::Attack:
            // Ramp from 0 to 1.0 over 'attack' seconds.
            envTime += dt;
            if (envelope.attack > 0.0f) {
                envLevel = envTime / envelope.attack;
            } else {
                envLevel = 1.0f;  // Instant attack if duration is 0
            }
            if (envLevel >= 1.0f) {
                envLevel = 1.0f;
                envStage = EnvStage::Decay;
                envTime  = 0.0f;
            }
            break;

        case EnvStage::Decay:
            // Ramp from 1.0 down to sustain level over 'decay' seconds.
            envTime += dt;
            if (envelope.decay > 0.0f) {
                float progress = envTime / envelope.decay;
                envLevel = 1.0f - (1.0f - envelope.sustain) * progress;
            } else {
                envLevel = envelope.sustain;
            }
            if (envLevel <= envelope.sustain) {
                envLevel = envelope.sustain;
                envStage = EnvStage::Sustain;
                envTime  = 0.0f;
            }
            break;

        case EnvStage::Sustain:
            // Hold at sustain level indefinitely. The note stays at this
            // volume until a NoteOff triggers the Release stage.
            envLevel = envelope.sustain;
            break;

        case EnvStage::Release:
            // Ramp from current level down to 0 over 'release' seconds.
            envTime += dt;
            if (envelope.release > 0.0f) {
                float progress = envTime / envelope.release;
                envLevel = envelope.sustain * (1.0f - progress);
            } else {
                envLevel = 0.0f;
            }
            if (envLevel <= 0.0f) {
                envLevel = 0.0f;
                envStage = EnvStage::Off;
                active   = false;  // Channel is now silent
            }
            break;

        case EnvStage::Off:
            // Channel is silent — nothing to do.
            break;
    }
}

void TrackerAudio::ChannelState::processEffect(const tracker::Effect& fx, int tick) {
    // Effects are processed once per tick. The behavior often differs between
    // tick 0 (the "row tick") and subsequent ticks.

    switch (fx.type) {
        case tracker::EffectType::Arpeggio:
            // 0xy: On tick 0, play the base note. On tick 1, play base+x semitones.
            // On tick 2, play base+y semitones. Cycle repeats every 3 ticks.
            if (fx.param != 0) {
                arpParam = fx.param;
                int step = tick % 3;
                int semiShift = 0;
                if (step == 1) semiShift = (arpParam >> 4) & 0x0F;
                if (step == 2) semiShift = arpParam & 0x0F;
                // Shift frequency by semitones: multiply by 2^(semitones/12).
                frequency = baseFreq * std::pow(2.0f, static_cast<float>(semiShift) / 12.0f);
            }
            break;

        case tracker::EffectType::SlideUp:
            // 1xx: On each tick (except tick 0), slide the pitch up by xx units.
            // "Units" here are ProTracker period units, but we approximate with Hz.
            if (tick > 0 && fx.param > 0) {
                frequency += static_cast<float>(fx.param);
                baseFreq = frequency;
            }
            break;

        case tracker::EffectType::SlideDown:
            // 2xx: On each tick (except tick 0), slide the pitch down.
            if (tick > 0 && fx.param > 0) {
                frequency -= static_cast<float>(fx.param);
                if (frequency < 20.0f) frequency = 20.0f;  // Don't go below audible
                baseFreq = frequency;
            }
            break;

        case tracker::EffectType::TonePorta:
            // 3xx: Slide toward the target note frequency at speed xx.
            if (tick == 0 && targetFreq == 0.0f) {
                // First row with portamento: target is already set from the note.
                targetFreq = frequency;
            }
            if (tick > 0 && fx.param > 0) {
                float speed = static_cast<float>(fx.param);
                if (frequency < targetFreq) {
                    frequency += speed;
                    if (frequency > targetFreq) frequency = targetFreq;
                } else if (frequency > targetFreq) {
                    frequency -= speed;
                    if (frequency < targetFreq) frequency = targetFreq;
                }
                baseFreq = frequency;
            }
            break;

        case tracker::EffectType::Vibrato:
            // 4xy: Vibrato with speed x and depth y.
            // Uses a sine LFO to modulate the frequency.
            if (fx.param != 0) {
                vibratoSpeed = static_cast<float>((fx.param >> 4) & 0x0F);
                vibratoDepth = static_cast<float>(fx.param & 0x0F);
            }
            if (tick > 0) {
                vibratoPhase += vibratoSpeed * 0.1f;
                float mod = std::sin(vibratoPhase) * vibratoDepth;
                frequency = baseFreq + mod;
            }
            break;

        case tracker::EffectType::SetVolume:
            // Cxx: Set channel volume to xx (0-64). Handled in processRow() above.
            // We handle it here too for completeness, but only on tick 0.
            if (tick == 0 && fx.param <= 64) {
                volume = static_cast<float>(fx.param) / 64.0f;
            }
            break;

        case tracker::EffectType::SetSpeed:
            // Fxx: Handled at the sequencer level in processRow().
            // Nothing to do per-channel.
            break;

        default:
            break;
    }
}
