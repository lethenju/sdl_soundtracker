/**
 * @file ModPlayer.cpp
 * @brief ProTracker MOD sample-based playback engine — implementation.
 *
 * Effect behaviour (ProTracker 2.3 reference):
 *
 *  0xy  Arpeggio      — tick 0: base; tick 1: +x semitones; tick 2: +y.
 *  1xx  Slide Up      — decrease period by xx each tick ≥ 1.
 *  2xx  Slide Down    — increase period by xx each tick ≥ 1.
 *  3xx  Tone Porta    — slide period toward target at speed xx each tick ≥ 1.
 *  4xy  Vibrato       — sine LFO on period: speed=x, depth=y.
 *  5xy  Porta+VolSlide— continue tone porta + volume slide.
 *  6xy  Vibr+VolSlide — continue vibrato + volume slide.
 *  9xx  Sample Offset — start sample at byte offset xx*512 (xx*256 words).
 *  Axy  Volume Slide  — x nibble = up per tick, y nibble = down per tick.
 *  Bxx  Pattern Jump  — jump to order entry xx at end of row.
 *  Cxx  Set Volume    — set volume to xx [0-64] on tick 0.
 *  Dxy  Pattern Break — break to row x*10+y in next order entry.
 *  E1x  Fine Slide Up — decrease period by x on tick 0.
 *  E2x  Fine Slide Dn — increase period by x on tick 0.
 *  E9x  Retrigger     — restart sample every x ticks.
 *  EAx  Fine Vol Up   — increase volume by x on tick 0.
 *  EBx  Fine Vol Down — decrease volume by x on tick 0.
 *  ECx  Note Cut      — silence at tick x.
 *  EDx  Note Delay    — delay note trigger until tick x.
 *  Fxx  Set Speed/BPM — xx < 0x20 → speed; xx ≥ 0x20 → BPM.
 */

#include "engine/ModPlayer.h"

#include <algorithm>
#include <cmath>
#include <cstring>

// ============================================================================
// File-scope helpers (pure maths, no ModPlayer state)
// ============================================================================

namespace {

inline constexpr float kAmigaClockPAL    = 3546895.0f;
inline constexpr int   kOutputSampleRate = 44100;

/// Convert an Amiga period value to a playback frequency in Hz (PAL clock).
float periodToFreq(uint16_t period) noexcept {
    if (period == 0) return 0.0f;
    return kAmigaClockPAL / static_cast<float>(period);
}

/// Compute the sample-advance step for a given playback frequency.
float freqToStep(float freq) noexcept {
    return freq / static_cast<float>(kOutputSampleRate);
}

/// Apply a signed 4-bit finetune offset to a period value.
/// Positive finetune → higher pitch → shorter (smaller) period.
uint16_t applyFineTune(uint16_t period, int8_t fineTune) noexcept {
    if (fineTune == 0 || period == 0) return period;
    // 1 unit = 1/8 semitone; 96 units per octave.
    const float ratio   = std::pow(2.0f, static_cast<float>(fineTune) / 96.0f);
    const int adjusted  = static_cast<int>(static_cast<float>(period) / ratio);
    return static_cast<uint16_t>(std::clamp(adjusted, 28, 65535));
}

// ProTracker sine table — 64 entries, range [-255, +255].
// Used by the vibrato LFO (effect 4xy).
inline constexpr int16_t kSineTable[64] = {
      0,  24,  49,  74,  97, 120, 141, 161,
    180, 197, 212, 224, 235, 244, 250, 253,
    255, 253, 250, 244, 235, 224, 212, 197,
    180, 161, 141, 120,  97,  74,  49,  24,
      0, -24, -49, -74, -97,-120,-141,-161,
   -180,-197,-212,-224,-235,-244,-250,-253,
   -255,-253,-250,-244,-235,-224,-212,-197,
   -180,-161,-141,-120, -97, -74, -49, -24
};

// Amiga period table (PAL, finetune 0).
// periods[octave][note] where octave 0 = C-1..B-1 in ProTracker.
inline constexpr uint16_t kPeriodTable[3][12] = {
    { 856, 808, 762, 720, 678, 640, 604, 570, 538, 508, 480, 453 },
    { 428, 404, 381, 360, 339, 320, 302, 285, 269, 254, 240, 226 },
    { 214, 202, 190, 180, 170, 160, 151, 143, 135, 127, 120, 113 },
};

/// Return the period that is 'semitones' above the given base period.
/// Used by arpeggio (effect 0xy).
uint16_t shiftPeriodBySemitones(uint16_t basePeriod, int semitones) noexcept {
    if (semitones == 0 || basePeriod == 0) return basePeriod;

    // Find the note in the period table and shift by semitones.
    for (int oct = 0; oct < 3; ++oct) {
        for (int note = 0; note < 12; ++note) {
            if (kPeriodTable[oct][note] == basePeriod) {
                int targetNote = note + semitones;
                int targetOct  = oct + targetNote / 12;
                targetNote %= 12;
                if (targetNote < 0) { targetNote += 12; --targetOct; }
                targetOct = std::clamp(targetOct, 0, 2);
                return kPeriodTable[targetOct][targetNote];
            }
        }
    }

    // Period not in table: approximate with equal temperament.
    const float ratio = std::pow(2.0f, static_cast<float>(semitones) / 12.0f);
    const int   shifted = static_cast<int>(
        static_cast<float>(basePeriod) / ratio);
    return static_cast<uint16_t>(std::clamp(shifted, 28, 65535));
}

}  // namespace

// ============================================================================
// ModPlayer — lifecycle
// ============================================================================

bool ModPlayer::init() {
    SDL_AudioSpec desired{};
    desired.freq     = kOutputSampleRate;
    desired.format   = AUDIO_F32SYS;
    desired.channels = 1;
    desired.samples  = 1024;
    desired.callback = &ModPlayer::audioCallback;
    desired.userdata = this;

    SDL_AudioSpec obtained{};
    m_device = SDL_OpenAudioDevice(nullptr, 0, &desired, &obtained, 0);
    return m_device != 0;
    // Audio starts paused; call play() to begin.
}

void ModPlayer::shutdown() {
    if (m_device != 0) {
        SDL_CloseAudioDevice(m_device);
        m_device = 0;
    }
}

void ModPlayer::load(const mod::ModFile* mod) {
    m_seq.mod          = mod;
    m_seq.playing      = false;
    m_seq.orderPos     = 0;
    m_seq.row          = 0;
    m_seq.tick         = 0;
    m_seq.speed        = 6;
    m_seq.bpm          = 125;
    m_seq.tickAccum    = 0.0f;
    m_seq.nextOrderPos = -1;
    m_seq.nextRow      = 0;
    for (auto& ch : m_channels) ch = ChannelState{};
}

// --- Transport ---

void ModPlayer::play() {
    if (m_device == 0 || m_seq.mod == nullptr) return;
    m_seq.playing   = true;
    m_seq.tick      = 0;
    m_seq.tickAccum = 0.0f;

    // Process the first row immediately so notes are armed before any audio
    // samples are generated. SDL is still paused here so no data race.
    processRow();

    SDL_PauseAudioDevice(m_device, 0);
}

void ModPlayer::stop() {
    m_seq.playing = false;
    SDL_PauseAudioDevice(m_device, 1);
    for (auto& ch : m_channels) ch.active = false;
}

void ModPlayer::setPosition(int orderPos, int row) {
    if (m_seq.mod == nullptr) return;
    m_seq.orderPos  = std::clamp(orderPos, 0,
                          static_cast<int>(m_seq.mod->songLength) - 1);
    m_seq.row       = std::clamp(row, 0, mod::kRowsPerPattern - 1);
    m_seq.tick      = 0;
    m_seq.tickAccum = 0.0f;
    for (auto& ch : m_channels) ch.active = false;
}

void ModPlayer::lock()   { if (m_device) SDL_LockAudioDevice(m_device); }
void ModPlayer::unlock() { if (m_device) SDL_UnlockAudioDevice(m_device); }

// ============================================================================
// ChannelState::updateStep
// ============================================================================

void ModPlayer::ChannelState::updateStep() noexcept {
    sampleStep = freqToStep(periodToFreq(period));
}

// ============================================================================
// ChannelState::trigger
// ============================================================================

void ModPlayer::ChannelState::trigger(
    const mod::ModSample* smp, uint16_t newPeriod, uint8_t vol)
{
    if (smp != nullptr) sample = smp;
    if (!sample || !sample->hasData()) {
        active = false;
        return;
    }

    period     = newPeriod;
    basePeriod = newPeriod;

    // Effect 9xx: start at byte offset (sampleOffset is in words × 2 = bytes).
    const float startByte = static_cast<float>(
        static_cast<uint32_t>(sampleOffset) * 2u);
    samplePos = (startByte < static_cast<float>(sample->data.size()))
                ? startByte : 0.0f;
    sampleOffset = 0;  // consumed

    if (vol != 0xFFu) volume = std::min<uint8_t>(vol, 64u);

    updateStep();

    vibratoPhase = 0;
    arpStep      = 0;
    cutTick      = 0;
    retrigInterval = 0;
    active       = true;
}

// ============================================================================
// ChannelState::generateSample
// ============================================================================

float ModPlayer::ChannelState::generateSample() {
    if (!active || !sample || sample->data.empty()) return 0.0f;

    const auto& data    = sample->data;
    const auto& info    = sample->info;
    const float dataLen = static_cast<float>(data.size());

    // Handle loop boundaries.
    if (info.isLooped()) {
        const float loopStart  = static_cast<float>(info.loopStart)  * 2.0f;
        const float loopLength = static_cast<float>(info.loopLength) * 2.0f;
        const float loopEnd    = loopStart + loopLength;

        if (samplePos >= loopEnd) {
            samplePos = loopStart
                      + std::fmod(samplePos - loopStart, loopLength);
        }
    } else if (samplePos >= dataLen) {
        active = false;
        return 0.0f;
    }

    // Linear interpolation between neighbouring samples for smoother pitch shift.
    const int   i0 = static_cast<int>(samplePos);
    const float fr = samplePos - static_cast<float>(i0);
    const int   i1 = i0 + 1;

    const float s0 = static_cast<float>(data[i0]) / 128.0f;
    const float s1 = (i1 < static_cast<int>(data.size()))
                   ? static_cast<float>(data[i1]) / 128.0f : s0;

    samplePos += sampleStep;
    return (s0 + fr * (s1 - s0)) * (static_cast<float>(volume) / 64.0f);
}

// ============================================================================
// ChannelState::initEffect  (called on tick 0 of each row)
// ============================================================================

void ModPlayer::ChannelState::initEffect(uint8_t effect, uint8_t param) {
    switch (effect) {
        case 0x03:  // 3xx: tone portamento — arm target; caller does NOT re-trigger
            if (param != 0) portaSpeed = param;
            break;

        case 0x04:  // 4xy: vibrato — set speed and depth
            if (param >> 4u)   vibratoSpeed = param >> 4u;
            if (param & 0x0Fu) vibratoDepth = param & 0x0Fu;
            break;

        case 0x05:  // 5xy: tone portamento + volume slide — arm vol-slide
        case 0x06:  // 6xy: vibrato + volume slide — arm vol-slide
            if (param != 0) volSlideParam = param;
            break;

        case 0x09:  // 9xx: sample offset — stored, applied in trigger()
            sampleOffset = static_cast<uint16_t>(param) * 256u;
            break;

        case 0x0A:  // Axy: volume slide — arm param
            if (param != 0) volSlideParam = param;
            break;

        case 0x0C:  // Cxx: set volume immediately on tick 0
            volume = std::min<uint8_t>(param, 64u);
            break;

        case 0x0E: {  // E-commands — tick-0 subtypes
            const uint8_t sub  = param >> 4u;
            const uint8_t data = param & 0x0Fu;
            switch (sub) {
                case 0x1:  // E1x: fine slide up
                    period = static_cast<uint16_t>(std::max(28, (int)period - data));
                    updateStep();
                    break;
                case 0x2:  // E2x: fine slide down
                    period = static_cast<uint16_t>(
                        std::min(65535, (int)period + data));
                    updateStep();
                    break;
                case 0x9:  // E9x: retrigger every x ticks
                    retrigInterval = data;
                    break;
                case 0xA:  // EAx: fine volume up
                    volume = static_cast<uint8_t>(std::min(64, (int)volume + data));
                    break;
                case 0xB:  // EBx: fine volume down
                    volume = static_cast<uint8_t>(std::max(0, (int)volume - data));
                    break;
                case 0xC:  // ECx: arm note cut at tick x
                    cutTick = data;
                    break;
                default: break;
            }
            break;
        }

        default: break;
    }
}

// ============================================================================
// ChannelState::processEffect  (called every tick ≥ 1)
// ============================================================================

void ModPlayer::ChannelState::processEffect(
    uint8_t effect, uint8_t param, int tick, int /*speed*/)
{
    switch (effect) {
        // 0xy: Arpeggio
        case 0x00:
            if (param != 0) {
                const int semitones =
                    (arpStep == 0) ? 0 :
                    (arpStep == 1) ? (param >> 4u) :
                                     (param & 0x0Fu);
                period = shiftPeriodBySemitones(basePeriod, semitones);
                updateStep();
                arpStep = (arpStep + 1) % 3;
            }
            break;

        // 1xx: Slide up (decrease period = raise pitch)
        case 0x01:
            period = static_cast<uint16_t>(std::max(28, (int)period - param));
            basePeriod = period;
            updateStep();
            break;

        // 2xx: Slide down (increase period = lower pitch)
        case 0x02:
            period = static_cast<uint16_t>(
                std::min(65535, (int)period + param));
            basePeriod = period;
            updateStep();
            break;

        // 3xx: Tone portamento — slide toward targetPeriod
        case 0x03:
            if (targetPeriod != 0) {
                if (period < targetPeriod) {
                    period = static_cast<uint16_t>(
                        std::min((int)targetPeriod, (int)period + portaSpeed));
                } else if (period > targetPeriod) {
                    period = static_cast<uint16_t>(
                        std::max((int)targetPeriod, (int)period - portaSpeed));
                }
                basePeriod = period;
                updateStep();
            }
            break;

        // 4xy: Vibrato — sine LFO on period
        case 0x04: {
            const int sine   = kSineTable[vibratoPhase & 63u];
            const int offset = (sine * vibratoDepth) >> 7;
            period = static_cast<uint16_t>(
                std::clamp((int)basePeriod + offset, 28, 65535));
            updateStep();
            vibratoPhase = static_cast<uint8_t>((vibratoPhase + vibratoSpeed) & 63u);
            break;
        }

        // 5xy: Tone portamento + volume slide
        case 0x05:
            if (targetPeriod != 0) {
                if (period < targetPeriod)
                    period = static_cast<uint16_t>(
                        std::min((int)targetPeriod, (int)period + portaSpeed));
                else if (period > targetPeriod)
                    period = static_cast<uint16_t>(
                        std::max((int)targetPeriod, (int)period - portaSpeed));
                basePeriod = period;
                updateStep();
            }
            {
                const uint8_t up   = volSlideParam >> 4u;
                const uint8_t down = volSlideParam & 0x0Fu;
                volume = static_cast<uint8_t>(
                    std::clamp((int)volume + up - down, 0, 64));
            }
            break;

        // 6xy: Vibrato + volume slide
        case 0x06: {
            const int sine   = kSineTable[vibratoPhase & 63u];
            const int offset = (sine * vibratoDepth) >> 7;
            period = static_cast<uint16_t>(
                std::clamp((int)basePeriod + offset, 28, 65535));
            updateStep();
            vibratoPhase = static_cast<uint8_t>((vibratoPhase + vibratoSpeed) & 63u);
            const uint8_t up   = volSlideParam >> 4u;
            const uint8_t down = volSlideParam & 0x0Fu;
            volume = static_cast<uint8_t>(
                std::clamp((int)volume + up - down, 0, 64));
            break;
        }

        // Axy: Volume slide
        case 0x0A: {
            const uint8_t up   = volSlideParam >> 4u;
            const uint8_t down = volSlideParam & 0x0Fu;
            volume = static_cast<uint8_t>(
                std::clamp((int)volume + up - down, 0, 64));
            break;
        }

        // E-commands — continuing tick effects
        case 0x0E: {
            const uint8_t sub  = param >> 4u;
            const uint8_t data = param & 0x0Fu;

            if (sub == 0x9 && data > 0 && (tick % data) == 0) {
                // E9x: retrigger sample
                samplePos = 0.0f;
                active    = (sample && sample->hasData());
            } else if (sub == 0xC && tick == static_cast<int>(cutTick)) {
                // ECx: note cut
                volume = 0;
            }
            break;
        }

        default: break;
    }
}

// ============================================================================
// Sequencer::advanceSample
// ============================================================================

bool ModPlayer::Sequencer::advanceSample() noexcept {
    tickAccum += 1.0f;
    const float spt = samplesPerTick();
    if (tickAccum >= spt) {
        tickAccum -= spt;
        return true;
    }
    return false;
}

// ============================================================================
// Audio pipeline
// ============================================================================

void ModPlayer::audioCallback(void* userdata, Uint8* stream, int len) {
    auto* player = static_cast<ModPlayer*>(userdata);
    auto* output = reinterpret_cast<float*>(stream);
    const int frames = len / static_cast<int>(sizeof(float));
    std::memset(stream, 0, static_cast<size_t>(len));
    player->renderAudio(output, frames);
}

void ModPlayer::renderAudio(float* output, int frames) {
    if (!m_seq.playing || m_seq.mod == nullptr) return;

    for (int i = 0; i < frames; ++i) {
        // Advance the sample clock; on a tick boundary step the sequencer.
        if (m_seq.advanceSample()) {
            ++m_seq.tick;

            if (m_seq.tick >= m_seq.speed) {
                // End of row: advance to the next row and process it.
                m_seq.tick = 0;
                advanceRow();
                processRow();   // arms notes and effect state for tick 0
            } else {
                processTick();  // continues per-tick effect modulation
            }
        }

        // Mix all active channels into one float sample.
        float mixed = 0.0f;
        const int nch = std::min<int>(
            m_seq.mod->channelCount, kMaxChannels);
        for (int ch = 0; ch < nch; ++ch) {
            mixed += m_channels[ch].generateSample();
        }
        output[i] = std::clamp(mixed, -1.0f, 1.0f);
    }
}

void ModPlayer::advanceRow() {
    if (m_seq.mod == nullptr) return;

    // Honour a pending pattern break or jump (set by effects Bxx / Dxy).
    if (m_seq.nextOrderPos >= 0) {
        m_seq.orderPos     = m_seq.nextOrderPos;
        m_seq.row          = m_seq.nextRow;
        m_seq.nextOrderPos = -1;
        m_seq.nextRow      = 0;
        return;
    }

    ++m_seq.row;
    if (m_seq.row >= mod::kRowsPerPattern) {
        m_seq.row = 0;
        ++m_seq.orderPos;
        if (m_seq.orderPos >= static_cast<int>(m_seq.mod->songLength)) {
            const int restart = static_cast<int>(m_seq.mod->restartPos);
            m_seq.orderPos = (restart < static_cast<int>(m_seq.mod->songLength))
                           ? restart : 0;
        }
    }
}

// ============================================================================
// processRow — arm notes and effects for a new row (tick 0)
// ============================================================================

void ModPlayer::processRow() {
    if (m_seq.mod == nullptr) return;
    const auto& mod = *m_seq.mod;

    const uint8_t patIdx = mod.order[m_seq.orderPos];
    if (patIdx >= static_cast<uint8_t>(mod.patternCount())) return;

    const auto& pattern  = mod.patterns[patIdx];
    const int   activeCh = std::min<int>(mod.channelCount, kMaxChannels);

    for (int ch = 0; ch < activeCh; ++ch) {
        const mod::ModCell& cell = pattern.at(m_seq.row, ch);
        ChannelState&       chan = m_channels[ch];

        // ---- Resolve sample reference ----
        const uint8_t smpIdx = cell.hasSample()
            ? cell.sample
            : static_cast<uint8_t>(chan.lastSampleIdx);

        const mod::ModSample* smp =
            (smpIdx >= 1 && smpIdx <= mod::kMaxSamples)
            ? &mod.samples[smpIdx] : nullptr;

        // Remember the sample for subsequent rows that don't specify one.
        if (cell.hasSample()) {
            chan.lastSampleIdx = cell.sample;
            // Inherit the sample's default volume if no note-level override.
            if (smp && !cell.hasNote()) {
                chan.volume = smp->info.volume;
            }
        }

        // ---- Pre-trigger effect setup ----
        // Effect 9xx (sample offset) must be armed BEFORE trigger() reads it.
        if (cell.effect == 0x09) {
            chan.sampleOffset = static_cast<uint16_t>(cell.effectParam) * 256u;
        }

        // ---- Note / sample trigger ----
        const bool isTonePorta = (cell.effect == 0x03);
        const bool isNoteDelay = (cell.effect == 0x0E)
                              && ((cell.effectParam >> 4u) == 0xD);

        if (cell.hasNote()) {
            const uint16_t tunedPeriod = (smp != nullptr)
                ? applyFineTune(cell.period, smp->info.fineTune)
                : cell.period;

            if (isTonePorta) {
                // 3xx: arm target period but do NOT retrigger.
                chan.targetPeriod = tunedPeriod;
                if (smp != nullptr) chan.sample = smp;
            } else if (!isNoteDelay) {
                // Normal trigger.
                const uint8_t vol = (cell.hasSample() && smp != nullptr)
                                  ? smp->info.volume : 0xFFu;
                chan.trigger(smp, tunedPeriod, vol);
            }
        }

        // ---- Reset per-row trigger state ----
        chan.cutTick        = 0;
        chan.retrigInterval = 0;

        // ---- Effect initialisation (tick 0) ----
        // Skip 9xx here — already handled above.
        if (cell.effect != 0x09) {
            chan.initEffect(cell.effect, cell.effectParam);
        }

        // ---- Sequencer-level effects ----
        switch (cell.effect) {
            case 0x0B:  // Bxx: pattern jump
                m_seq.nextOrderPos =
                    std::min<int>(cell.effectParam,
                                  static_cast<int>(mod.songLength) - 1);
                m_seq.nextRow = 0;
                break;

            case 0x0D:  // Dxy: pattern break
                m_seq.nextOrderPos = m_seq.orderPos + 1;
                if (m_seq.nextOrderPos >= static_cast<int>(mod.songLength))
                    m_seq.nextOrderPos = 0;
                m_seq.nextRow = std::min(
                    static_cast<int>(
                        (cell.effectParam >> 4u) * 10u
                        + (cell.effectParam & 0x0Fu)),
                    mod::kRowsPerPattern - 1);
                break;

            case 0x0F:  // Fxx: set speed or BPM
                if (cell.effectParam < 0x20u)
                    m_seq.speed = std::max(1, (int)cell.effectParam);
                else
                    m_seq.bpm   = std::max(32, (int)cell.effectParam);
                break;

            default: break;
        }
    }
}

// ============================================================================
// processTick — per-tick effect modulation (tick ≥ 1)
// ============================================================================

void ModPlayer::processTick() {
    if (m_seq.mod == nullptr) return;
    const auto& mod = *m_seq.mod;

    const uint8_t patIdx = mod.order[m_seq.orderPos];
    if (patIdx >= static_cast<uint8_t>(mod.patternCount())) return;

    const auto& pattern  = mod.patterns[patIdx];
    const int   activeCh = std::min<int>(mod.channelCount, kMaxChannels);

    for (int ch = 0; ch < activeCh; ++ch) {
        const mod::ModCell& cell = pattern.at(m_seq.row, ch);
        ChannelState&       chan = m_channels[ch];

        // EDx: note delay — trigger note at the specified tick.
        if (cell.effect == 0x0E && (cell.effectParam >> 4u) == 0xD) {
            const int delayTick = cell.effectParam & 0x0Fu;
            if (m_seq.tick == delayTick && cell.hasNote()) {
                const uint8_t smpIdx = cell.hasSample()
                    ? cell.sample
                    : static_cast<uint8_t>(chan.lastSampleIdx);
                const mod::ModSample* smp =
                    (smpIdx >= 1 && smpIdx <= mod::kMaxSamples)
                    ? &mod.samples[smpIdx] : nullptr;
                const uint16_t tunedPeriod = (smp != nullptr)
                    ? applyFineTune(cell.period, smp->info.fineTune)
                    : cell.period;
                const uint8_t vol = (smp != nullptr) ? smp->info.volume : 0xFFu;
                chan.trigger(smp, tunedPeriod, vol);
            }
        }

        chan.processEffect(cell.effect, cell.effectParam,
                           m_seq.tick, m_seq.speed);
    }
}
