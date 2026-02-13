/**
 * @file SongEditor.cpp
 * @brief Implementation of the song order list editor.
 *
 * Displays the song order (list of pattern indices) and allows the user
 * to add/remove entries, change pattern assignments, and adjust global
 * song settings (speed, BPM).
 */

#include "tracker/SongEditor.h"
#include "engine/Input.h"
#include "engine/Renderer.h"
#include <algorithm>
#include <cstdio>

void SongEditor::init(tracker::Song* song) {
    m_song = song;
}

bool SongEditor::handleInput(const Input& input) {
    if (!m_song) return false;
    bool modified = false;

    // --- Navigate the order list ---
    if (input.isKeyPressed(SDL_SCANCODE_UP)) {
        m_cursorPos = std::max(0, m_cursorPos - 1);
    }
    if (input.isKeyPressed(SDL_SCANCODE_DOWN)) {
        m_cursorPos = std::min(m_song->orderLength - 1, m_cursorPos + 1);
    }

    // --- Change the pattern at the current position (Left/Right) ---
    if (input.isKeyPressed(SDL_SCANCODE_RIGHT)) {
        int& pat = reinterpret_cast<int&>(m_song->order[m_cursorPos]);
        // Use a temporary to avoid UB with uint8_t reference
        uint8_t val = m_song->order[m_cursorPos];
        val = static_cast<uint8_t>(std::min(static_cast<int>(val) + 1, m_song->patternCount - 1));
        m_song->order[m_cursorPos] = val;
        modified = true;
    }
    if (input.isKeyPressed(SDL_SCANCODE_LEFT)) {
        uint8_t val = m_song->order[m_cursorPos];
        val = static_cast<uint8_t>(std::max(static_cast<int>(val) - 1, 0));
        m_song->order[m_cursorPos] = val;
        modified = true;
    }

    // --- Insert a new entry after cursor (Enter key) ---
    if (input.isKeyPressed(SDL_SCANCODE_RETURN)) {
        if (m_song->orderLength < tracker::Song::kMaxOrderLength) {
            // Shift entries down to make room.
            for (int i = m_song->orderLength; i > m_cursorPos + 1; --i) {
                m_song->order[i] = m_song->order[i - 1];
            }
            m_song->orderLength++;
            m_cursorPos++;
            m_song->order[m_cursorPos] = 0;  // Default to pattern 0
            modified = true;
        }
    }

    // --- Delete the entry at cursor (Delete key) ---
    if (input.isKeyPressed(SDL_SCANCODE_DELETE) || input.isKeyPressed(SDL_SCANCODE_BACKSPACE)) {
        if (m_song->orderLength > 1) {
            // Shift entries up to fill the gap.
            for (int i = m_cursorPos; i < m_song->orderLength - 1; ++i) {
                m_song->order[i] = m_song->order[i + 1];
            }
            m_song->orderLength--;
            if (m_cursorPos >= m_song->orderLength) {
                m_cursorPos = m_song->orderLength - 1;
            }
            modified = true;
        }
    }

    // --- Add a new pattern to the pool (N key) ---
    if (input.isKeyPressed(SDL_SCANCODE_N)) {
        if (m_song->patternCount < tracker::Song::kMaxPatterns) {
            m_song->patternCount++;
            modified = true;
        }
    }

    // --- Adjust speed ([ and ] keys) ---
    if (input.isKeyPressed(SDL_SCANCODE_LEFTBRACKET)) {
        m_song->speed = std::max(1, m_song->speed - 1);
        modified = true;
    }
    if (input.isKeyPressed(SDL_SCANCODE_RIGHTBRACKET)) {
        m_song->speed = std::min(31, m_song->speed + 1);
        modified = true;
    }

    // --- Adjust BPM (Shift + [ and ]) ---
    if (input.isKeyDown(SDL_SCANCODE_LSHIFT) || input.isKeyDown(SDL_SCANCODE_RSHIFT)) {
        if (input.isKeyPressed(SDL_SCANCODE_LEFTBRACKET)) {
            m_song->bpm = std::max(32, m_song->bpm - 1);
            modified = true;
        }
        if (input.isKeyPressed(SDL_SCANCODE_RIGHTBRACKET)) {
            m_song->bpm = std::min(255, m_song->bpm + 1);
            modified = true;
        }
    }

    // --- Scroll ---
    int halfVisible = kVisibleEntries / 2;
    m_scrollY = m_cursorPos - halfVisible;
    m_scrollY = std::clamp(m_scrollY, 0,
                            std::max(0, m_song->orderLength - kVisibleEntries));

    return modified;
}

void SongEditor::render(Renderer& renderer, int screenW, int screenH) {
    if (!m_song) return;

    int y = 50;
    int leftCol = 20;

    // --- Title ---
    char titleBuf[64];
    std::snprintf(titleBuf, sizeof(titleBuf), "Song: %s", m_song->title);
    renderer.drawText(leftCol, y, titleBuf, Color::trkTextBright(), 2);
    y += 28;

    // --- Song settings ---
    char settingsBuf[64];
    std::snprintf(settingsBuf, sizeof(settingsBuf),
                   "Speed: %02d  BPM: %03d  Patterns: %d  Length: %d",
                   m_song->speed, m_song->bpm, m_song->patternCount, m_song->orderLength);
    renderer.drawText(leftCol, y, settingsBuf, Color::trkText());
    y += 20;

    // --- Column headers ---
    renderer.drawText(leftCol, y, "Pos  Pattern", Color::trkTextDim());
    y += 14;

    // --- Order list ---
    for (int vi = 0; vi < kVisibleEntries; ++vi) {
        int idx = m_scrollY + vi;
        if (idx >= m_song->orderLength) break;

        int ey = y + vi * 12;
        bool isCurrent = (idx == m_cursorPos);

        // Highlight current entry.
        if (isCurrent) {
            renderer.drawRect(
                Rect(static_cast<float>(leftCol - 4), static_cast<float>(ey - 1),
                     200.0f, 11.0f),
                Color::trkCursor());
        }

        char lineBuf[32];
        std::snprintf(lineBuf, sizeof(lineBuf), " %02X   %02X", idx, m_song->order[idx]);

        Color lineColor = isCurrent ? Color::trkTextBright() : Color::trkText();
        renderer.drawText(leftCol, ey, lineBuf, lineColor);
    }

    // --- Help text ---
    renderer.drawText(leftCol, screenH - 20,
                       "Up/Down: navigate | Left/Right: change pattern | Enter: insert | Del: remove",
                       Color::trkTextDim());
    renderer.drawText(leftCol, screenH - 34,
                       "[ / ]: speed | Shift+[ / ]: BPM | N: new pattern",
                       Color::trkTextDim());
}
