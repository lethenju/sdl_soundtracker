/**
 * @file InstrumentEditor.cpp
 * @brief Implementation of the instrument editor view.
 *
 * The instrument editor allows modifying waveform type, ADSR envelope
 * parameters, volume, and fine tuning for each of the 31 instruments.
 * It also renders visual previews of the waveform and envelope shapes.
 */

#include "tracker/InstrumentEditor.h"
#include "engine/Input.h"
#include "engine/Renderer.h"
#include "engine/TrackerAudio.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iostream>
#include <numbers>

void InstrumentEditor::init(tracker::Song* song, TrackerAudio* audio) {
    m_song  = song;
    m_audio = audio;
}

void InstrumentEditor::setInstrument(int index) {
    m_currentInst = std::clamp(index, 1, tracker::Instrument::kMaxInstruments);
}

bool InstrumentEditor::handleInput(const Input& input) {
    if (!m_song) return false;
    bool modified = false;

    auto& inst = m_song->instruments[m_currentInst];

    // --- Navigate between instruments ---
    if (input.isKeyPressed(SDL_SCANCODE_KP_PLUS) || input.isKeyPressed(SDL_SCANCODE_EQUALS)) {
        m_currentInst = std::min(tracker::Instrument::kMaxInstruments, m_currentInst + 1);
    }
    if (input.isKeyPressed(SDL_SCANCODE_KP_MINUS) || input.isKeyPressed(SDL_SCANCODE_MINUS)) {
        m_currentInst = std::max(1, m_currentInst - 1);
    }

    // --- Navigate between parameters ---
    if (input.isKeyPressed(SDL_SCANCODE_UP)) {
        m_selectedParam = (m_selectedParam - 1 + kParamCount) % kParamCount;
    }
    if (input.isKeyPressed(SDL_SCANCODE_DOWN)) {
        m_selectedParam = (m_selectedParam + 1) % kParamCount;
    }

    // --- Adjust selected parameter with Left/Right ---
    bool left  = input.isKeyPressed(SDL_SCANCODE_LEFT);
    bool right = input.isKeyPressed(SDL_SCANCODE_RIGHT);
    if (left || right) {
        float delta = right ? 0.01f : -0.01f;
        float bigDelta = right ? 0.1f : -0.1f;

        // Hold Shift for larger increments
        bool shift = input.isKeyDown(SDL_SCANCODE_LSHIFT) || input.isKeyDown(SDL_SCANCODE_RSHIFT);
        float d = shift ? bigDelta : delta;

        switch (m_selectedParam) {
            case 0: {
                // Waveform: cycle through types
                int wf = static_cast<int>(inst.waveform);
                wf += (right ? 1 : -1);
                int count = static_cast<int>(tracker::Waveform::Count);
                wf = (wf + count) % count;
                inst.waveform = static_cast<tracker::Waveform>(wf);
                modified = true;
                break;
            }
            case 1:
                inst.envelope.attack = std::clamp(inst.envelope.attack + d, 0.0f, 2.0f);
                modified = true;
                break;
            case 2:
                inst.envelope.decay = std::clamp(inst.envelope.decay + d, 0.0f, 2.0f);
                modified = true;
                break;
            case 3:
                inst.envelope.sustain = std::clamp(inst.envelope.sustain + d, 0.0f, 1.0f);
                modified = true;
                break;
            case 4:
                inst.envelope.release = std::clamp(inst.envelope.release + d, 0.0f, 2.0f);
                modified = true;
                break;
            case 5:
                inst.volume = std::clamp(inst.volume + d, 0.0f, 1.0f);
                modified = true;
                break;
            case 6: {
                int ft = inst.fineTune + (right ? 1 : -1);
                inst.fineTune = static_cast<int8_t>(std::clamp(ft, -8, 7));
                modified = true;
                break;
            }
        }
    }

    return modified;
}

void InstrumentEditor::render(Renderer& renderer, int screenW, int screenH) {
    if (!m_song) return;

    const auto& inst = m_song->instruments[m_currentInst];

    int y = 50;
    int leftCol = 20;
    int valueCol = 200;

    // --- Title ---
    char title[64];
    std::snprintf(title, sizeof(title), "Instrument %02X: %s", m_currentInst, inst.name);
    renderer.drawText(leftCol, y, title, Color::trkTextBright(), 2);
    y += 24;

    // --- Parameter list ---
    struct ParamDisplay {
        const char* label;
        char value[32];
    };

    ParamDisplay params[kParamCount];

    // Waveform
    std::snprintf(params[0].value, sizeof(params[0].value), "< %s >",
                   tracker::kWaveformNames[static_cast<int>(inst.waveform)]);
    params[0].label = "Waveform";

    // ADSR
    std::snprintf(params[1].value, sizeof(params[1].value), "%.3f s", inst.envelope.attack);
    params[1].label = "Attack";

    std::snprintf(params[2].value, sizeof(params[2].value), "%.3f s", inst.envelope.decay);
    params[2].label = "Decay";

    std::snprintf(params[3].value, sizeof(params[3].value), "%.2f", inst.envelope.sustain);
    params[3].label = "Sustain";

    std::snprintf(params[4].value, sizeof(params[4].value), "%.3f s", inst.envelope.release);
    params[4].label = "Release";

    std::snprintf(params[5].value, sizeof(params[5].value), "%.2f", inst.volume);
    params[5].label = "Volume";

    std::snprintf(params[6].value, sizeof(params[6].value), "%+d", inst.fineTune);
    params[6].label = "Fine Tune";

    for (int i = 0; i < kParamCount; ++i) {
        y += 16;
        Color labelColor = (i == m_selectedParam) ? Color::trkAccent() : Color::trkText();
        Color valueColor = (i == m_selectedParam) ? Color::trkTextBright() : Color::trkText();

        // Highlight the selected parameter row.
        if (i == m_selectedParam) {
            renderer.drawRect(
                Rect(static_cast<float>(leftCol - 4), static_cast<float>(y - 2),
                     static_cast<float>(screenW - 40), 12.0f),
                Color::trkRowHighlight());
        }

        renderer.drawText(leftCol, y, params[i].label, labelColor);
        renderer.drawText(valueCol, y, params[i].value, valueColor);
    }

    // --- Waveform preview ---
    y += 30;
    renderer.drawText(leftCol, y, "Waveform Preview:", Color::trkTextDim());
    y += 14;
    drawWaveformPreview(renderer, leftCol, y, 300, 80, inst.waveform);

    // --- Envelope graph ---
    y += 100;
    renderer.drawText(leftCol, y, "Envelope:", Color::trkTextDim());
    y += 14;
    drawEnvelopeGraph(renderer, leftCol, y, 400, 100, inst.envelope);

    // --- Help text ---
    renderer.drawText(leftCol, screenH - 20,
                       "Up/Down: select param | Left/Right: adjust | +/-: change instrument",
                       Color::trkTextDim());
}

void InstrumentEditor::drawWaveformPreview(Renderer& r, int x, int y, int w, int h,
                                            tracker::Waveform wf) {
    // Draw a border.
    r.drawRect(Rect(static_cast<float>(x), static_cast<float>(y),
                     static_cast<float>(w), static_cast<float>(h)),
               Color::trkSeparator(), false);

    // Draw one cycle of the waveform as a line graph.
    int midY = y + h / 2;
    float amplitude = static_cast<float>(h) / 2.0f - 2.0f;  // Leave 2px margin

    for (int px = 0; px < w - 1; ++px) {
        // Map pixel position to phase [0, 2*pi].
        float phase0 = static_cast<float>(px)     / static_cast<float>(w) * 2.0f * std::numbers::pi_v<float>;
        float phase1 = static_cast<float>(px + 1) / static_cast<float>(w) * 2.0f * std::numbers::pi_v<float>;

        auto sampleAt = [&](float phase) -> float {
            switch (wf) {
                case tracker::Waveform::Sine:
                    return std::sin(phase);
                case tracker::Waveform::Square:
                    return (phase < std::numbers::pi_v<float>) ? 1.0f : -1.0f;
                case tracker::Waveform::Sawtooth:
                    return 1.0f - (phase / std::numbers::pi_v<float>);
                case tracker::Waveform::Triangle: {
                    float t = phase / (2.0f * std::numbers::pi_v<float>);
                    return 4.0f * std::abs(t - 0.5f) - 1.0f;
                }
                case tracker::Waveform::Noise:
                    // Show a jagged line for noise preview.
                    return (static_cast<float>(px * 7 % 13) / 6.5f) - 1.0f;
                default:
                    return 0.0f;
            }
        };

        float s0 = sampleAt(phase0);
        float s1 = sampleAt(phase1);

        int y0 = midY - static_cast<int>(s0 * amplitude);
        int y1 = midY - static_cast<int>(s1 * amplitude);

        r.drawLine(Vec2(static_cast<float>(x + px),     static_cast<float>(y0)),
                   Vec2(static_cast<float>(x + px + 1), static_cast<float>(y1)),
                   Color::trkWaveform());
    }
}

void InstrumentEditor::drawEnvelopeGraph(Renderer& r, int x, int y, int w, int h,
                                          const tracker::Envelope& env) {
    // Draw a border.
    r.drawRect(Rect(static_cast<float>(x), static_cast<float>(y),
                     static_cast<float>(w), static_cast<float>(h)),
               Color::trkSeparator(), false);

    // ADSR envelope visualization:
    // The x-axis represents time, the y-axis represents amplitude (0 at bottom, 1 at top).
    // We divide the width into 4 segments proportional to A, D, S-hold, R durations.
    float totalTime = env.attack + env.decay + 0.5f + env.release;  // 0.5s sustain hold
    if (totalTime <= 0.0f) return;

    float pixelsPerSecond = static_cast<float>(w) / totalTime;
    float amplitude = static_cast<float>(h) - 4.0f;  // 2px margins top and bottom

    // Attack: 0 → 1
    int xA = x;
    int xD = xA + static_cast<int>(env.attack * pixelsPerSecond);
    int xS = xD + static_cast<int>(env.decay * pixelsPerSecond);
    int xR = xS + static_cast<int>(0.5f * pixelsPerSecond);  // Sustain hold duration
    int xEnd = xR + static_cast<int>(env.release * pixelsPerSecond);

    int bottom = y + h - 2;
    int top    = y + 2;

    auto levelToY = [&](float level) -> int {
        return bottom - static_cast<int>(level * amplitude);
    };

    // Draw the 4 segments as connected lines.
    Color lineColor = Color::trkEnvelope();

    // Attack: from (xA, bottom) to (xD, top)
    r.drawLine(Vec2(static_cast<float>(xA), static_cast<float>(levelToY(0.0f))),
               Vec2(static_cast<float>(xD), static_cast<float>(levelToY(1.0f))),
               lineColor);

    // Decay: from (xD, top) to (xS, sustain level)
    r.drawLine(Vec2(static_cast<float>(xD), static_cast<float>(levelToY(1.0f))),
               Vec2(static_cast<float>(xS), static_cast<float>(levelToY(env.sustain))),
               lineColor);

    // Sustain hold: horizontal line at sustain level
    r.drawLine(Vec2(static_cast<float>(xS), static_cast<float>(levelToY(env.sustain))),
               Vec2(static_cast<float>(xR), static_cast<float>(levelToY(env.sustain))),
               lineColor);

    // Release: from (xR, sustain) to (xEnd, 0)
    r.drawLine(Vec2(static_cast<float>(xR), static_cast<float>(levelToY(env.sustain))),
               Vec2(static_cast<float>(xEnd), static_cast<float>(levelToY(0.0f))),
               lineColor);

    // Labels for each stage
    r.drawText(xA + 2,            y + h + 4, "A", Color::trkTextDim());
    r.drawText((xA + xD) / 2,    y + h + 4, "D", Color::trkTextDim());
    r.drawText((xD + xS + xR) / 3, y + h + 4, "S", Color::trkTextDim());
    r.drawText((xR + xEnd) / 2,  y + h + 4, "R", Color::trkTextDim());
}
