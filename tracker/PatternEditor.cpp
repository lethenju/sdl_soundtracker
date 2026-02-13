/**
 * @file PatternEditor.cpp
 * @brief Implementation of the pattern editor view.
 *
 * The pattern editor is the main composing interface. It renders a scrollable
 * grid of 64 rows x 4 channels and handles keyboard input for navigation
 * and note entry using a piano-style key mapping.
 */

#include "tracker/PatternEditor.h"
#include "engine/Input.h"
#include "engine/Renderer.h"
#include "engine/TrackerAudio.h"
#include <algorithm>
#include <cstdio>

void PatternEditor::init(tracker::Song* song, TrackerAudio* audio) {
    m_song  = song;
    m_audio = audio;
}

void PatternEditor::setOrderPos(int pos) {
    if (m_song) {
        m_orderPos = std::clamp(pos, 0, m_song->orderLength - 1);
    }
}

// =============================================================================
// Keyboard-to-note mapping
// =============================================================================

tracker::Note PatternEditor::scancodeToNote(SDL_Scancode key, int baseOctave) {
    // ProTracker piano keyboard layout:
    //
    // Lower row (base octave):
    //   Z  S  X  D  C  V  G  B  H  N  J  M
    //   C  C# D  D# E  F  F# G  G# A  A# B
    //
    // Upper row (base octave + 1):
    //   Q  2  W  3  E  R  5  T  6  Y  7  U
    //   C  C# D  D# E  F  F# G  G# A  A# B

    using NN = tracker::NoteName;
    struct Mapping { SDL_Scancode scan; tracker::NoteName name; int octaveOffset; };

    static constexpr Mapping mappings[] = {
        // Lower row — base octave
        {SDL_SCANCODE_Z, NN::C,  0}, {SDL_SCANCODE_S, NN::Cs, 0},
        {SDL_SCANCODE_X, NN::D,  0}, {SDL_SCANCODE_D, NN::Ds, 0},
        {SDL_SCANCODE_C, NN::E,  0}, {SDL_SCANCODE_V, NN::F,  0},
        {SDL_SCANCODE_G, NN::Fs, 0}, {SDL_SCANCODE_B, NN::G,  0},
        {SDL_SCANCODE_H, NN::Gs, 0}, {SDL_SCANCODE_N, NN::A,  0},
        {SDL_SCANCODE_J, NN::As, 0}, {SDL_SCANCODE_M, NN::B,  0},
        // Upper row — octave + 1
        {SDL_SCANCODE_Q, NN::C,  1}, {SDL_SCANCODE_2, NN::Cs, 1},
        {SDL_SCANCODE_W, NN::D,  1}, {SDL_SCANCODE_3, NN::Ds, 1},
        {SDL_SCANCODE_E, NN::E,  1}, {SDL_SCANCODE_R, NN::F,  1},
        {SDL_SCANCODE_5, NN::Fs, 1}, {SDL_SCANCODE_T, NN::G,  1},
        {SDL_SCANCODE_6, NN::Gs, 1}, {SDL_SCANCODE_Y, NN::A,  1},
        {SDL_SCANCODE_7, NN::As, 1}, {SDL_SCANCODE_U, NN::B,  1},
    };

    for (const auto& m : mappings) {
        if (key == m.scan) {
            int oct = baseOctave + m.octaveOffset;
            if (oct < 0) oct = 0;
            if (oct > 7) oct = 7;
            return tracker::Note{m.name, static_cast<uint8_t>(oct)};
        }
    }

    return tracker::Note{};  // Empty — key doesn't map to a note
}

// =============================================================================
// Input handling
// =============================================================================

bool PatternEditor::handleInput(const Input& input) {
    if (!m_song) return false;
    bool modified = false;

    int patIdx = m_song->order[m_orderPos];
    auto& pattern = m_song->patterns[patIdx];

    // --- Toggle edit mode ---
    // When edit mode is on, key presses enter notes into the pattern.
    // When off, keys are ignored for note entry (navigation still works).
    if (input.isKeyPressed(SDL_SCANCODE_SPACE)) {
        m_editMode = !m_editMode;
    }

    // --- Cursor navigation ---
    if (input.isKeyPressed(SDL_SCANCODE_UP)) {
        m_cursorRow = (m_cursorRow - 1 + tracker::Pattern::kRows) % tracker::Pattern::kRows;
    }
    if (input.isKeyPressed(SDL_SCANCODE_DOWN)) {
        m_cursorRow = (m_cursorRow + 1) % tracker::Pattern::kRows;
    }
    if (input.isKeyPressed(SDL_SCANCODE_LEFT)) {
        m_cursorCol--;
        if (m_cursorCol < 0) {
            m_cursorCol = 3;  // Wrap to effect column of previous channel
            m_cursorChan--;
            if (m_cursorChan < 0) m_cursorChan = tracker::Pattern::kChannels - 1;
        }
    }
    if (input.isKeyPressed(SDL_SCANCODE_RIGHT)) {
        m_cursorCol++;
        if (m_cursorCol > 3) {
            m_cursorCol = 0;  // Wrap to note column of next channel
            m_cursorChan++;
            if (m_cursorChan >= tracker::Pattern::kChannels) m_cursorChan = 0;
        }
    }
    // Tab / Shift+Tab: jump between channels
    if (input.isKeyPressed(SDL_SCANCODE_TAB)) {
        if (input.isKeyDown(SDL_SCANCODE_LSHIFT) || input.isKeyDown(SDL_SCANCODE_RSHIFT)) {
            m_cursorChan = (m_cursorChan - 1 + tracker::Pattern::kChannels) % tracker::Pattern::kChannels;
        } else {
            m_cursorChan = (m_cursorChan + 1) % tracker::Pattern::kChannels;
        }
    }
    // Page Up/Down: jump 16 rows
    if (input.isKeyPressed(SDL_SCANCODE_PAGEUP)) {
        m_cursorRow = std::max(0, m_cursorRow - 16);
    }
    if (input.isKeyPressed(SDL_SCANCODE_PAGEDOWN)) {
        m_cursorRow = std::min(tracker::Pattern::kRows - 1, m_cursorRow + 16);
    }
    // Home/End: first/last row
    if (input.isKeyPressed(SDL_SCANCODE_HOME)) {
        m_cursorRow = 0;
    }
    if (input.isKeyPressed(SDL_SCANCODE_END)) {
        m_cursorRow = tracker::Pattern::kRows - 1;
    }

    // --- Octave change with + / - keys ---
    if (input.isKeyPressed(SDL_SCANCODE_KP_PLUS) || input.isKeyPressed(SDL_SCANCODE_EQUALS)) {
        m_octave = std::min(7, m_octave + 1);
    }
    if (input.isKeyPressed(SDL_SCANCODE_KP_MINUS) || input.isKeyPressed(SDL_SCANCODE_MINUS)) {
        m_octave = std::max(0, m_octave - 1);
    }

    // --- Delete current cell ---
    if (input.isKeyPressed(SDL_SCANCODE_DELETE) || input.isKeyPressed(SDL_SCANCODE_BACKSPACE)) {
        pattern.at(m_cursorRow, m_cursorChan) = tracker::Cell{};
        modified = true;
    }

    // --- Note-off entry (key: 1 on main keyboard when in note column) ---
    if (m_editMode && m_cursorCol == 0 && input.isKeyPressed(SDL_SCANCODE_1)) {
        auto& cell = pattern.at(m_cursorRow, m_cursorChan);
        cell.note = tracker::Note{tracker::NoteName::NoteOff, 0};
        cell.instrument = static_cast<uint8_t>(m_currentInst);
        m_cursorRow = (m_cursorRow + m_editStep) % tracker::Pattern::kRows;
        modified = true;
    }

    // --- Note entry (piano keyboard) ---
    if (m_editMode && m_cursorCol == 0) {
        // Scan all piano keys. We check isKeyPressed so each key triggers
        // only once per press, not continuously while held.
        for (int sc = SDL_SCANCODE_A; sc <= SDL_SCANCODE_Z; ++sc) {
            auto scancode = static_cast<SDL_Scancode>(sc);
            if (input.isKeyPressed(scancode)) {
                auto note = scancodeToNote(scancode, m_octave);
                if (note.isNote()) {
                    auto& cell = pattern.at(m_cursorRow, m_cursorChan);
                    cell.note       = note;
                    cell.instrument = static_cast<uint8_t>(m_currentInst);

                    // Preview the note through the audio engine.
                    if (m_audio) {
                        m_audio->previewNote(note, m_currentInst);
                    }

                    // Advance cursor by edit step.
                    m_cursorRow = (m_cursorRow + m_editStep) % tracker::Pattern::kRows;
                    modified = true;
                    break;  // Only one note per frame
                }
            }
            else if (input.isKeyReleased(scancode)) {
                m_audio->stopPreview();
            }
        }
        // Also check number keys for upper-row notes (2, 3, 5, 6, 7)
        for (int sc = SDL_SCANCODE_1; sc <= SDL_SCANCODE_0; ++sc) {
            auto scancode = static_cast<SDL_Scancode>(sc);
            if (scancode == SDL_SCANCODE_1) continue;  // Already used for note-off
            if (input.isKeyPressed(scancode)) {
                auto note = scancodeToNote(scancode, m_octave);
                if (note.isNote()) {
                    auto& cell = pattern.at(m_cursorRow, m_cursorChan);
                    cell.note       = note;
                    cell.instrument = static_cast<uint8_t>(m_currentInst);
                    if (m_audio) m_audio->previewNote(note, m_currentInst);
                    m_cursorRow = (m_cursorRow + m_editStep) % tracker::Pattern::kRows;
                    modified = true;
                    break;
                }
            }
        }
    }

    // --- Keep scroll position centered on cursor ---
    // Show the cursor roughly in the middle of the visible area.
    int halfVisible = m_visibleRows / 2;
    m_scrollY = m_cursorRow - halfVisible;
    m_scrollY = std::clamp(m_scrollY, 0, tracker::Pattern::kRows - m_visibleRows);

    return modified;
}

// =============================================================================
// Rendering
// =============================================================================

void PatternEditor::render(Renderer& renderer, int screenW, int screenH, int playRow) {
    if (!m_song) return;

    // Calculate how many rows we can display.
    int availableHeight = screenH - kTopOffset - 20;  // 20px bottom margin
    m_visibleRows = availableHeight / kRowHeight;
    if (m_visibleRows > tracker::Pattern::kRows) m_visibleRows = tracker::Pattern::kRows;

    int patIdx = m_song->order[m_orderPos];
    const auto& pattern = m_song->patterns[patIdx];

    // --- Draw channel headers ---
    for (int ch = 0; ch < tracker::Pattern::kChannels; ++ch) {
        int hx = kLeftMargin + ch * kChannelWidth;
        // Header background
        renderer.drawRect(Rect(static_cast<float>(hx), static_cast<float>(kTopOffset),
                               static_cast<float>(kChannelWidth - 2), static_cast<float>(kHeaderHeight - 2)),
                          Color::trkHeader());
        // Channel label
        char label[16];
        std::snprintf(label, sizeof(label), "Channel %d", ch + 1);
        renderer.drawText(hx + 4, kTopOffset + 4, label, Color::trkTextBright());

        // Draw vertical separator line on the right edge of each channel.
        if (ch < tracker::Pattern::kChannels - 1) {
            int sx = kLeftMargin + (ch + 1) * kChannelWidth - 1;
            renderer.drawLine(
                Vec2(static_cast<float>(sx), static_cast<float>(kTopOffset)),
                Vec2(static_cast<float>(sx), static_cast<float>(screenH - 20)),
                Color::trkSeparator());
        }
    }

    // --- Draw pattern rows ---
    int gridTop = kTopOffset + kHeaderHeight;

    for (int vi = 0; vi < m_visibleRows; ++vi) {
        int row = m_scrollY + vi;
        if (row >= tracker::Pattern::kRows) break;

        int y = gridTop + vi * kRowHeight;
        bool isCursorRow    = (row == m_cursorRow);
        bool isPlayRow      = (row == playRow);
        bool isHighlightRow = (row % 16 == 0);  // ProTracker highlights every 16th row
        bool isAltRow       = (row % 4 == 0);    // Slightly different shade every 4 rows

        // --- Row background ---
        Color bgColor = Color::trkBackground();
        if (isAltRow)       bgColor = Color::trkRowAlt();
        if (isHighlightRow) bgColor = Color::trkRowHighlight();
        if (isPlayRow)      bgColor = Color::trkPlayRow();

        // Draw full-width row background.
        renderer.drawRect(
            Rect(0, static_cast<float>(y),
                 static_cast<float>(screenW), static_cast<float>(kRowHeight)),
            bgColor);

        // --- Row number ---
        drawRowNumber(renderer, 2, y + 1, row, isCursorRow);

        // --- Cells for each channel ---
        for (int ch = 0; ch < tracker::Pattern::kChannels; ++ch) {
            int cx = kLeftMargin + ch * kChannelWidth + 2;
            const auto& cell = pattern.at(row, ch);

            // Determine which sub-column the cursor is on (if this is the cursor cell).
            int curCol = -1;
            if (isCursorRow && ch == m_cursorChan) {
                curCol = m_cursorCol;
            }

            drawCell(renderer, cx, y + 1, cell, isHighlightRow, isCursorRow && ch == m_cursorChan, curCol);
        }
    }

    // --- Edit mode indicator ---
    if (m_editMode) {
        renderer.drawText(screenW - 80, kTopOffset + 4, "EDIT", Color::red(), 1);
    }
}

void PatternEditor::drawRowNumber(Renderer& r, int x, int y, int row, bool isCurrent) {
    Color c = isCurrent ? Color::trkTextBright() : Color::trkTextDim();
    char buf[4];
    std::snprintf(buf, sizeof(buf), "%02X", row);
    r.drawText(x, y, buf, c);
}

void PatternEditor::drawCell(Renderer& r, int x, int y, const tracker::Cell& cell,
                              bool isHighlightRow, bool isCursorRow, int cursorCol) {
    // Cell layout (in characters, each char = 8px):
    //   NNN OI VV EEE
    //   0-2 34 56 789    (character positions)
    //
    // Where:
    //   NNN = Note name + octave (e.g. "C-4", "...", "===")
    //   OI  = Instrument number as 2 hex digits
    //   VV  = Volume as 2 hex digits (or ".." if unchanged)
    //   EEE = Effect type + 2-digit parameter

    char buf[16];
    constexpr int charW = 8;  // 8px per character at scale 1

    // --- Draw cursor highlight ---
    if (isCursorRow && cursorCol >= 0) {
        // Highlight the sub-column the cursor is on.
        int hlX = x, hlW = 0;
        switch (cursorCol) {
            case 0: hlX = x;                    hlW = 3 * charW; break;  // Note
            case 1: hlX = x + 4 * charW;        hlW = 2 * charW; break;  // Instrument
            case 2: hlX = x + 7 * charW;        hlW = 2 * charW; break;  // Volume
            case 3: hlX = x + 10 * charW;       hlW = 3 * charW; break;  // Effect
        }
        r.drawRect(Rect(static_cast<float>(hlX), static_cast<float>(y - 1),
                         static_cast<float>(hlW), static_cast<float>(kRowHeight)),
                   Color::trkCursor());
    }

    // --- Note ---
    if (cell.note.isEmpty()) {
        r.drawText(x, y, "...", Color::trkTextDim());
    } else if (cell.note.isNoteOff()) {
        r.drawText(x, y, "===", Color::trkTextDim());
    } else {
        int nameIdx = static_cast<int>(cell.note.name);
        std::snprintf(buf, sizeof(buf), "%s%d",
                       tracker::kNoteStrings[nameIdx], cell.note.octave);
        r.drawText(x, y, buf, Color::trkNote());
    }

    // --- Instrument ---
    if (cell.instrument > 0) {
        std::snprintf(buf, sizeof(buf), "%02X", cell.instrument);
        r.drawText(x + 4 * charW, y, buf, Color::trkInstrument());
    } else {
        r.drawText(x + 4 * charW, y, "..", Color::trkTextDim());
    }

    // --- Volume ---
    if (cell.volume <= 64) {
        std::snprintf(buf, sizeof(buf), "%02X", cell.volume);
        r.drawText(x + 7 * charW, y, buf, Color::trkVolume());
    } else {
        r.drawText(x + 7 * charW, y, "..", Color::trkTextDim());
    }

    // --- Effect ---
    if (cell.effect.type != tracker::EffectType::None || cell.effect.param != 0) {
        std::snprintf(buf, sizeof(buf), "%01X%02X",
                       static_cast<int>(cell.effect.type), cell.effect.param);
        r.drawText(x + 10 * charW, y, buf, Color::trkEffect());
    } else {
        r.drawText(x + 10 * charW, y, "...", Color::trkTextDim());
    }
}
