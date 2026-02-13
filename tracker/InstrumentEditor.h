/**
 * @file InstrumentEditor.h
 * @brief UI for editing instrument parameters (waveform, ADSR, volume, tuning).
 *
 * Allows the user to select a waveform type, visually adjust the ADSR
 * envelope, set volume and fine-tune. Displays real-time waveform and
 * envelope shape previews drawn with the renderer primitives.
 *
 * Accessed via F2 in the tracker.
 */

#pragma once

#include "tracker/Types.h"

class Input;
class Renderer;
class TrackerAudio;

class InstrumentEditor {
public:
    void init(tracker::Song* song, TrackerAudio* audio);
    bool handleInput(const Input& input);
    void render(Renderer& renderer, int screenW, int screenH);

    [[nodiscard]] int currentInstrument() const { return m_currentInst; }
    void setInstrument(int index);

private:
    tracker::Song*  m_song  = nullptr;
    TrackerAudio*   m_audio = nullptr;
    int m_currentInst   = 1;   ///< Currently selected instrument (1-31)
    int m_selectedParam = 0;   ///< Which parameter is highlighted for editing

    /**
     * @brief Number of editable parameters.
     *
     * 0: Waveform
     * 1: Attack
     * 2: Decay
     * 3: Sustain
     * 4: Release
     * 5: Volume
     * 6: Fine Tune
     */
    static constexpr int kParamCount = 7;

    /// @brief Draw the ADSR envelope as a line graph.
    void drawEnvelopeGraph(Renderer& r, int x, int y, int w, int h,
                           const tracker::Envelope& env);

    /// @brief Draw a waveform preview (one cycle of the selected waveform).
    void drawWaveformPreview(Renderer& r, int x, int y, int w, int h,
                             tracker::Waveform wf);
};
