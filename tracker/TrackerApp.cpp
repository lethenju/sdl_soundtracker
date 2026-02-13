/**
 * @file TrackerApp.cpp
 * @brief Implementation of the top-level tracker application.
 *
 * Initializes all systems, runs the main loop, handles view switching
 * (F1/F2/F3), transport controls (Right Ctrl = play/stop), and renders
 * the status bars.
 */

#include "tracker/TrackerApp.h"
#include <cstdio>

// =============================================================================
// Lifecycle
// =============================================================================

bool TrackerApp::init() {
    // --- Initialize SDL (video + audio subsystems) ---
    if (!m_engine.init("ProTracker", kScreenW, kScreenH)) {
        std::fprintf(stderr, "Engine init failed\n");
        return false;
    }

    // --- Initialize the 2D renderer ---
    m_renderer.init(m_engine.renderer());

    // --- Initialize the audio engine ---
    if (!m_audio.init()) {
        std::fprintf(stderr, "Audio init failed\n");
        return false;
    }

    // --- Create a default song with example instruments ---
    createDefaultSong();

    // --- Attach the song to the audio engine ---
    m_audio.setSong(&m_song);

    // --- Initialize all editor views ---
    m_patternEditor.init(&m_song, &m_audio);
    m_instrumentEditor.init(&m_song, &m_audio);
    m_songEditor.init(&m_song);

    return true;
}

void TrackerApp::run() {
    Uint64 lastTime = SDL_GetPerformanceCounter();
    Uint64 freq = SDL_GetPerformanceFrequency();

    while (!m_input.quitRequested()) {
        // --- Timing ---
        Uint64 now = SDL_GetPerformanceCounter();
        float dt = static_cast<float>(now - lastTime) / static_cast<float>(freq);
        lastTime = now;

        // Cap delta time to prevent physics explosion after breakpoints/lag.
        if (dt > 0.05f) dt = 0.05f;

        // --- Input ---
        m_input.beginFrame();
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            m_input.processEvent(event);
        }

        // --- Update + Render ---
        update(dt);
        render();
    }
}

void TrackerApp::shutdown() {
    m_audio.shutdown();
    m_engine.shutdown();
}

// =============================================================================
// Update
// =============================================================================

void TrackerApp::update(float /*dt*/) {
    // --- View switching (F1/F2/F3) ---
    if (m_input.isKeyPressed(SDL_SCANCODE_F1)) {
        m_currentView = TrackerView::Pattern;
    }
    if (m_input.isKeyPressed(SDL_SCANCODE_F2)) {
        m_currentView = TrackerView::Instrument;
    }
    if (m_input.isKeyPressed(SDL_SCANCODE_F3)) {
        m_currentView = TrackerView::Song;
    }

    // --- Transport: Right Ctrl = play/stop ---
    if (m_input.isKeyPressed(SDL_SCANCODE_RCTRL) || m_input.isKeyPressed(SDL_SCANCODE_F5)) {
        if (m_audio.isPlaying()) {
            m_audio.stop();
        } else {
            // Lock audio before setting position to prevent data races.
            m_audio.lock();
            m_audio.setSong(&m_song);
            m_audio.unlock();
            m_audio.setPosition(m_patternEditor.currentOrderPos(),
                                 m_patternEditor.cursorRow());
            m_audio.play();
        }
    }

    // --- Stop playback with F8 ---
    if (m_input.isKeyPressed(SDL_SCANCODE_F8)) {
        m_audio.stop();
    }

    // --- Play from start with F6 ---
    if (m_input.isKeyPressed(SDL_SCANCODE_F6)) {
        m_audio.lock();
        m_audio.setSong(&m_song);
        m_audio.unlock();
        m_audio.setPosition(0, 0);
        m_audio.play();
    }

    // --- Delegate to the active editor view ---
    bool modified = false;
    switch (m_currentView) {
        case TrackerView::Pattern:
            modified = m_patternEditor.handleInput(m_input);
            break;
        case TrackerView::Instrument:
            modified = m_instrumentEditor.handleInput(m_input);
            break;
        case TrackerView::Song:
            modified = m_songEditor.handleInput(m_input);
            break;
    }

    // If song data was modified, update the audio engine's reference.
    // This ensures the audio callback sees the latest data.
    if (modified && m_audio.isPlaying()) {
        m_audio.lock();
        m_audio.setSong(&m_song);
        m_audio.unlock();
    }
}

// =============================================================================
// Rendering
// =============================================================================

void TrackerApp::render() {
    m_renderer.clear(Color::trkBackground());

    drawTopBar();

    // --- Draw the active editor view ---
    switch (m_currentView) {
        case TrackerView::Pattern: {
            // Compute the playback row for highlighting.
            // Only highlight if we're playing and viewing the same pattern.
            int playRow = -1;
            if (m_audio.isPlaying() &&
                m_audio.currentOrderPos() == m_patternEditor.currentOrderPos()) {
                playRow = m_audio.currentRow();
            }
            m_patternEditor.render(m_renderer, kScreenW, kScreenH, playRow);
            break;
        }
        case TrackerView::Instrument:
            m_instrumentEditor.render(m_renderer, kScreenW, kScreenH);
            break;
        case TrackerView::Song:
            m_songEditor.render(m_renderer, kScreenW, kScreenH);
            break;
    }

    drawStatusBar();

    m_renderer.present();
}

void TrackerApp::drawTopBar() {
    // Background
    m_renderer.drawRect(Rect(0, 0, static_cast<float>(kScreenW), 28.0f),
                         Color::trkHeader());

    // Song title
    char titleBuf[64];
    std::snprintf(titleBuf, sizeof(titleBuf), "Song: %s", m_song.title);
    m_renderer.drawText(8, 6, titleBuf, Color::trkTextBright());

    // View tabs — highlight the active one.
    const char* tabs[] = {"F1:Pattern", "F2:Instr", "F3:Song"};
    Color tabColors[] = {
        m_currentView == TrackerView::Pattern    ? Color::trkAccent() : Color::trkTextDim(),
        m_currentView == TrackerView::Instrument ? Color::trkAccent() : Color::trkTextDim(),
        m_currentView == TrackerView::Song       ? Color::trkAccent() : Color::trkTextDim(),
    };
    int tabX = 350;
    for (int i = 0; i < 3; ++i) {
        m_renderer.drawText(tabX, 6, tabs[i], tabColors[i]);
        tabX += 100;
    }

    // Transport status
    const char* transportStr = m_audio.isPlaying() ? "PLAYING" : "STOPPED";
    Color transportColor = m_audio.isPlaying() ? Color::green() : Color::trkTextDim();
    m_renderer.drawText(kScreenW - 80, 6, transportStr, transportColor);
}

void TrackerApp::drawStatusBar() {
    int y = kScreenH - 16;

    // Background
    m_renderer.drawRect(Rect(0, static_cast<float>(y - 2),
                              static_cast<float>(kScreenW), 18.0f),
                         Color::trkStatusBar());

    // Status info
    char buf[128];
    std::snprintf(buf, sizeof(buf),
                   "Oct:%d  Inst:%02X  Pos:%02X/%02X  Row:%02X  Spd:%02d  BPM:%03d",
                   m_patternEditor.currentOctave(),
                   m_patternEditor.currentInstrument(),
                   m_audio.isPlaying() ? m_audio.currentOrderPos() : m_patternEditor.currentOrderPos(),
                   m_song.orderLength,
                   m_audio.isPlaying() ? m_audio.currentRow() : m_patternEditor.cursorRow(),
                   m_song.speed,
                   m_song.bpm);
    m_renderer.drawText(8, y, buf, Color::trkText());

    // Edit mode indicator
    if (m_patternEditor.isEditMode()) {
        m_renderer.drawText(kScreenW - 48, y, "EDIT", Color::red());
    }
}

// =============================================================================
// Default song
// =============================================================================

void TrackerApp::createDefaultSong() {
    // Set up a song with some default instruments so the user can immediately
    // start entering notes and hear something.

    std::snprintf(m_song.title, sizeof(m_song.title), "New Song");
    m_song.speed = 6;
    m_song.bpm   = 125;
    m_song.orderLength  = 1;
    m_song.patternCount = 1;
    m_song.order[0] = 0;

    // --- Instrument 1: Square lead ---
    auto& inst1 = m_song.instruments[1];
    inst1.waveform = tracker::Waveform::Square;
    inst1.envelope = {0.01f, 0.1f, 0.6f, 0.3f};
    inst1.volume   = 0.5f;
    std::snprintf(inst1.name, sizeof(inst1.name), "Square Lead");

    // --- Instrument 2: Sine bass ---
    auto& inst2 = m_song.instruments[2];
    inst2.waveform = tracker::Waveform::Sine;
    inst2.envelope = {0.005f, 0.15f, 0.5f, 0.2f};
    inst2.volume   = 0.6f;
    std::snprintf(inst2.name, sizeof(inst2.name), "Sine Bass");

    // --- Instrument 3: Sawtooth pad ---
    auto& inst3 = m_song.instruments[3];
    inst3.waveform = tracker::Waveform::Sawtooth;
    inst3.envelope = {0.1f, 0.2f, 0.7f, 0.5f};
    inst3.volume   = 0.35f;
    std::snprintf(inst3.name, sizeof(inst3.name), "Saw Pad");

    // --- Instrument 4: Noise percussion ---
    auto& inst4 = m_song.instruments[4];
    inst4.waveform = tracker::Waveform::Noise;
    inst4.envelope = {0.001f, 0.05f, 0.0f, 0.05f};
    inst4.volume   = 0.4f;
    std::snprintf(inst4.name, sizeof(inst4.name), "Noise Hit");

    // --- Instrument 5: Triangle mellow ---
    auto& inst5 = m_song.instruments[5];
    inst5.waveform = tracker::Waveform::Triangle;
    inst5.envelope = {0.02f, 0.1f, 0.8f, 0.4f};
    inst5.volume   = 0.5f;
    std::snprintf(inst5.name, sizeof(inst5.name), "Triangle Mellow");
}
