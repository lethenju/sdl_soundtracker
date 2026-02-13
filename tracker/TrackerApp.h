/**
 * @file TrackerApp.h
 * @brief Top-level tracker application — owns and orchestrates everything.
 *
 * TrackerApp is the equivalent of the old Game class, but for the tracker.
 * It owns the engine systems (Engine, Renderer, Input, TrackerAudio),
 * the song data, and the three editor views (Pattern, Instrument, Song).
 *
 * Responsibilities:
 * - Initialize and shut down SDL, audio, and rendering
 * - Run the main loop (input → update → render at ~60 FPS)
 * - Switch between views with F1/F2/F3
 * - Handle transport controls (play/stop)
 * - Draw the status bar and top bar
 */

#pragma once

#include "engine/Engine.h"
#include "engine/Input.h"
#include "engine/Renderer.h"
#include "engine/TrackerAudio.h"
#include "tracker/InstrumentEditor.h"
#include "tracker/PatternEditor.h"
#include "tracker/SongEditor.h"
#include "tracker/Types.h"

/**
 * @brief Which editor view is currently active.
 *
 * F1 = Pattern (the main composing view)
 * F2 = Instrument (waveform + ADSR editing)
 * F3 = Song (order list + settings)
 */
enum class TrackerView {
    Pattern,
    Instrument,
    Song,
};

class TrackerApp {
public:
    /// @brief Initialize SDL, audio, renderer, and create default song data.
    [[nodiscard]] bool init();

    /// @brief Run the main loop until the user quits.
    void run();

    /// @brief Clean up all resources.
    void shutdown();

private:
    /// @brief Update one frame: process input, update editors.
    void update(float dt);

    /// @brief Render one frame: draw the active editor view + status bars.
    void render();

    /// @brief Draw the top bar (song title, view tabs, transport status).
    void drawTopBar();

    /// @brief Draw the bottom status bar (octave, instrument, position, etc.).
    void drawStatusBar();

    /// @brief Create a default song with some example data for testing.
    void createDefaultSong();

    // --- Systems ---
    Engine       m_engine;
    Input        m_input;
    Renderer     m_renderer;
    TrackerAudio m_audio;

    // --- Song data (owned by value) ---
    tracker::Song m_song;

    // --- Editor views ---
    PatternEditor    m_patternEditor;
    InstrumentEditor m_instrumentEditor;
    SongEditor       m_songEditor;
    TrackerView      m_currentView = TrackerView::Pattern;

    // --- Screen dimensions ---
    static constexpr int kScreenW = 960;
    static constexpr int kScreenH = 640;
};
