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
// UI constants — shared between drawTopBar() and update()
// =============================================================================

namespace {
    // "OPEN MOD" button in the top bar (x, y, w, h in screen pixels).
    // Sits right of the F7:MOD tab and left of the transport indicator.
    constexpr int kOpenBtnX = 714;
    constexpr int kOpenBtnY = 4;
    constexpr int kOpenBtnW = 74;  // "OPEN MOD" = 8 chars × 8 px + 5 px side padding × 2
    constexpr int kOpenBtnH = 20;
} // namespace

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

    // --- Initialize the synthesizer audio engine ---
    if (!m_audio.init()) {
        std::fprintf(stderr, "Audio init failed\n");
        return false;
    }

    // --- Initialize the MOD player (separate SDL audio device) ---
    if (!m_modPlayer.init()) {
        std::fprintf(stderr, "MOD player init failed\n");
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
    m_modPlayer.shutdown();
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

    // --- Transport: Right Ctrl / F5 = play/stop ---
    if (m_input.isKeyPressed(SDL_SCANCODE_RCTRL) || m_input.isKeyPressed(SDL_SCANCODE_F5)) {
        if (m_modLoaded) {
            // MOD mode: toggle the MOD player.
            if (m_modPlayer.isPlaying()) {
                m_modPlayer.stop();
            } else {
                m_modPlayer.setPosition(0, 0);
                m_modPlayer.play();
            }
        } else {
            // Synth mode: toggle the synthesizer engine.
            if (m_audio.isPlaying()) {
                m_audio.stop();
            } else {
                m_audio.lock();
                m_audio.setSong(&m_song);
                m_audio.unlock();
                m_audio.setPosition(m_patternEditor.currentOrderPos(),
                                     m_patternEditor.cursorRow());
                m_audio.play();
            }
        }
    }

    // --- Stop playback with F8 ---
    if (m_input.isKeyPressed(SDL_SCANCODE_F8)) {
        m_audio.stop();
        m_modPlayer.stop();
    }

    // --- Play from start with F6 ---
    if (m_input.isKeyPressed(SDL_SCANCODE_F6)) {
        if (m_modLoaded) {
            m_modPlayer.setPosition(0, 0);
            m_modPlayer.play();
        } else {
            m_audio.lock();
            m_audio.setSong(&m_song);
            m_audio.unlock();
            m_audio.setPosition(0, 0);
            m_audio.play();
        }
    }

    // --- F7: load and play ACESLOW2.MOD (toggle play/stop when already loaded) ---
    if (m_input.isKeyPressed(SDL_SCANCODE_F7)) {
        if (m_modLoaded && m_modPlayer.isPlaying()) {
            m_modPlayer.stop();
        } else if (m_modLoaded) {
            m_modPlayer.setPosition(0, 0);
            m_modPlayer.play();
        } else {
            // Look for the MOD file next to the executable or in the project root.
            // Try the current working directory first, then the executable directory.
            if (!loadMod("ACESLOW2.MOD")) {
                std::fprintf(stderr, "Could not load ACESLOW2.MOD\n");
            }
        }
    }

    // --- "OPEN MOD" button click ---
    // Left-click inside the button rect → open the native file dialog.
    // showOpenFileDialog() blocks until the user confirms or cancels;
    // the SDL audio callback keeps running safely on its own thread.
    if (m_input.isMouseButtonPressed(SDL_BUTTON_LEFT)) {
        const int mx = m_input.mouseX();
        const int my = m_input.mouseY();
        if (mx >= kOpenBtnX && mx < kOpenBtnX + kOpenBtnW &&
            my >= kOpenBtnY && my < kOpenBtnY + kOpenBtnH) {
            auto path = showOpenFileDialog(
                "Open MOD File",
                {{"MOD files", {"mod", "MOD", "s3m", "S3M"}}});
            if (path) {
                if (!loadMod(*path)) {
                    std::fprintf(stderr, "Failed to load MOD: %s\n",
                                 path->string().c_str());
                }
            }
        }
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

    // Title: show MOD title when a MOD is loaded, otherwise the synth song title.
    char titleBuf[64];
    if (m_modLoaded) {
        std::snprintf(titleBuf, sizeof(titleBuf), "MOD: %s", m_modFile.title);
    } else {
        std::snprintf(titleBuf, sizeof(titleBuf), "Song: %s", m_song.title);
    }
    m_renderer.drawText(8, 6, titleBuf, Color::trkTextBright());

    // View tabs — highlight the active one.
    const char* tabs[] = {"F1:Pattern", "F2:Instr", "F3:Song"};
    Color tabColors[] = {
        m_currentView == TrackerView::Pattern    ? Color::trkAccent() : Color::trkTextDim(),
        m_currentView == TrackerView::Instrument ? Color::trkAccent() : Color::trkTextDim(),
        m_currentView == TrackerView::Song       ? Color::trkAccent() : Color::trkTextDim(),
    };
    // F7 tab: highlight when a MOD is loaded.
    m_renderer.drawText(650, 6, "F7:MOD",
        m_modLoaded ? Color::trkAccent() : Color::trkTextDim());

    // "OPEN MOD" button — filled rectangle with a hover highlight.
    const int mx = m_input.mouseX();
    const int my = m_input.mouseY();
    const bool btnHover = (mx >= kOpenBtnX && mx < kOpenBtnX + kOpenBtnW &&
                           my >= kOpenBtnY && my < kOpenBtnY + kOpenBtnH);
    const Color btnBg = btnHover ? Color::trkAccent() : Color{55, 55, 105};
    m_renderer.drawRect(
        Rect(static_cast<float>(kOpenBtnX), static_cast<float>(kOpenBtnY),
             static_cast<float>(kOpenBtnW), static_cast<float>(kOpenBtnH)),
        btnBg);
    m_renderer.drawText(kOpenBtnX + 5, kOpenBtnY + 6, "OPEN MOD",
        Color::trkTextBright());

    int tabX = 350;
    for (int i = 0; i < 3; ++i) {
        m_renderer.drawText(tabX, 6, tabs[i], tabColors[i]);
        tabX += 100;
    }

    // Transport status — reflects whichever engine is active.
    const bool playing = m_modLoaded ? m_modPlayer.isPlaying() : m_audio.isPlaying();
    const char* transportStr = playing ? "PLAYING" : "STOPPED";
    Color transportColor = playing ? Color::green() : Color::trkTextDim();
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
    if (m_modLoaded) {
        std::snprintf(buf, sizeof(buf),
                       "MOD  Pos:%02X/%02X  Row:%02X  Ch:%d  [F7:play/stop  F8:stop]",
                       m_modPlayer.currentOrderPos(),
                       m_modFile.songLength,
                       m_modPlayer.currentRow(),
                       m_modFile.channelCount);
    } else {
        std::snprintf(buf, sizeof(buf),
                       "Oct:%d  Inst:%02X  Pos:%02X/%02X  Row:%02X  Spd:%02d  BPM:%03d",
                       m_patternEditor.currentOctave(),
                       m_patternEditor.currentInstrument(),
                       m_audio.isPlaying() ? m_audio.currentOrderPos()
                                           : m_patternEditor.currentOrderPos(),
                       m_song.orderLength,
                       m_audio.isPlaying() ? m_audio.currentRow()
                                           : m_patternEditor.cursorRow(),
                       m_song.speed,
                       m_song.bpm);
    }
    m_renderer.drawText(8, y, buf, Color::trkText());

    // Edit mode indicator
    if (m_patternEditor.isEditMode()) {
        m_renderer.drawText(kScreenW - 48, y, "EDIT", Color::red());
    }
}

// =============================================================================
// MOD loading
// =============================================================================

bool TrackerApp::loadMod(const std::filesystem::path& path) {
    auto result = mod::ModParser::parseFile(path);
    if (!result) {
        std::fprintf(stderr, "MOD parse error: %s\n", result.error().c_str());
        return false;
    }

    // Stop both engines before swapping data.
    m_audio.stop();
    m_modPlayer.stop();

    m_modFile  = std::move(result).take();
    m_modLoaded = true;

    m_modPlayer.lock();
    m_modPlayer.load(&m_modFile);
    m_modPlayer.unlock();

    std::fprintf(stdout, "Loaded MOD: \"%s\"  patterns:%d  samples:%d  channels:%d\n",
                 m_modFile.title,
                 m_modFile.patternCount(),
                 [&] {
                     int n = 0;
                     for (int i = 1; i <= mod::kMaxSamples; ++i)
                         if (m_modFile.samples[i].hasData()) ++n;
                     return n;
                 }(),
                 m_modFile.channelCount);

    m_modPlayer.play();
    return true;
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
