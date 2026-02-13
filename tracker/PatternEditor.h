/**
 * @file PatternEditor.h
 * @brief The main pattern editing view — the heart of the tracker UI.
 *
 * Displays the pattern grid (64 rows x 4 channels), handles cursor
 * movement, keyboard-to-note mapping (piano layout), and cell editing.
 * This is the primary view where the user composes music.
 *
 * Layout (ProTracker-style):
 *   Row | Channel 1      | Channel 2      | Channel 3      | Channel 4
 *   00  | C-4 01 40 000  | ... 00 .. 000  | ... 00 .. 000  | ... 00 .. 000
 *   01  | ... 00 .. 000  | D#5 02 32 000  | ... 00 .. 000  | ... 00 .. 000
 *   ...
 *
 * Each cell shows: Note Instrument Volume Effect
 * The cursor can be positioned on any sub-column (note, inst, vol, fx).
 */

#pragma once

#include "tracker/Types.h"
#include <SDL2/SDL.h>

class Input;
class Renderer;
class TrackerAudio;

class PatternEditor {
public:
    /**
     * @brief Initialize the editor with a song to edit.
     * @param song  Pointer to the song data (owned by TrackerApp).
     * @param audio Pointer to the audio engine (for note preview).
     */
    void init(tracker::Song* song, TrackerAudio* audio);

    /**
     * @brief Process keyboard input for one frame.
     *
     * Handles cursor movement (arrow keys, tab, page up/down),
     * note entry (piano keyboard mapping), and editing commands.
     *
     * @param input The input state for this frame.
     * @return True if any song data was modified.
     */
    bool handleInput(const Input& input);

    /**
     * @brief Render the pattern grid to the screen.
     * @param renderer The renderer to draw with.
     * @param screenW  Screen width in pixels.
     * @param screenH  Screen height in pixels.
     * @param playRow  Current playback row (-1 if not playing or different pattern).
     */
    void render(Renderer& renderer, int screenW, int screenH, int playRow);

    // --- Accessors ---
    [[nodiscard]] int cursorRow()     const { return m_cursorRow; }
    [[nodiscard]] int cursorChannel() const { return m_cursorChan; }
    [[nodiscard]] int cursorColumn()  const { return m_cursorCol; }
    [[nodiscard]] int currentOrderPos() const { return m_orderPos; }
    [[nodiscard]] int currentOctave() const { return m_octave; }
    [[nodiscard]] int currentInstrument() const { return m_currentInst; }
    [[nodiscard]] bool isEditMode() const { return m_editMode; }

    void setOrderPos(int pos);
    void setOctave(int oct) { m_octave = std::clamp(oct, 0, 7); }
    void setCurrentInstrument(int inst) { m_currentInst = std::clamp(inst, 1, 31); }

private:
    tracker::Song*  m_song  = nullptr;
    TrackerAudio*   m_audio = nullptr;

    int  m_orderPos   = 0;   ///< Position in the song order list
    int  m_cursorRow  = 0;   ///< Current row in the pattern
    int  m_cursorChan = 0;   ///< Current channel (0-3)
    int  m_cursorCol  = 0;   ///< Sub-column: 0=note, 1=inst, 2=vol, 3=effect
    int  m_octave     = 4;   ///< Base octave for note entry
    int  m_currentInst = 1;  ///< Currently selected instrument for note entry
    int  m_editStep   = 1;   ///< Rows to advance after entering a note
    bool m_editMode   = false; ///< True when note entry is active (toggle with Space)

    int  m_scrollY      = 0;  ///< First visible row
    int  m_visibleRows  = 32; ///< How many rows fit on screen

    // --- Layout constants ---
    static constexpr int kChannelWidth  = 152; ///< Pixels per channel column
    static constexpr int kRowHeight     = 10;  ///< Pixels per row
    static constexpr int kHeaderHeight  = 28;  ///< Top header area height
    static constexpr int kLeftMargin    = 28;  ///< Width of the row number column
    static constexpr int kTopOffset     = 40;  ///< Vertical offset from screen top

    /**
     * @brief Map an SDL scancode to a note using the piano keyboard layout.
     *
     * Lower row (Z-M): C to B in the base octave
     * Upper row (Q-U):  C to B in octave+1
     * Returns an Empty note if the key doesn't map to a note.
     */
    static tracker::Note scancodeToNote(SDL_Scancode key, int baseOctave);

    /// @brief Draw a row number in the left margin.
    void drawRowNumber(Renderer& r, int x, int y, int row, bool isCurrent);

    /// @brief Draw a single cell (note + instrument + volume + effect).
    void drawCell(Renderer& r, int x, int y, const tracker::Cell& cell,
                  bool isHighlightRow, bool isCursorRow, int cursorCol);
};
