/**
 * @file SongEditor.h
 * @brief UI for editing the song order list and global song settings.
 *
 * The song order is a sequence of pattern indices that defines playback
 * order. This editor allows adding, removing, and reordering entries.
 * Also shows song-level settings: title, speed (ticks/row), BPM.
 *
 * Accessed via F3 in the tracker.
 */

#pragma once

#include "tracker/Types.h"

class Input;
class Renderer;

class SongEditor {
public:
    void init(tracker::Song* song);
    bool handleInput(const Input& input);
    void render(Renderer& renderer, int screenW, int screenH);

    [[nodiscard]] int cursorPos() const { return m_cursorPos; }

private:
    tracker::Song* m_song      = nullptr;
    int m_cursorPos             = 0;     ///< Position in the order list
    int m_scrollY               = 0;     ///< First visible entry
    static constexpr int kVisibleEntries = 32;
};
