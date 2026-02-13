/**
 * @file test_types.cpp
 * @brief CppUnit tests for the core tracker data types in Types.h.
 *
 * Validates note frequency calculations, MIDI conversion, data structure
 * defaults, and constexpr table correctness.
 */

#include <cppunit/TestFixture.h>
#include <cppunit/extensions/HelperMacros.h>
#include "tracker/Types.h"
#include <cmath>

class TypesTest : public CppUnit::TestFixture {
    CPPUNIT_TEST_SUITE(TypesTest);
    CPPUNIT_TEST(testNoteFrequencyA4);
    CPPUNIT_TEST(testNoteFrequencyC4);
    CPPUNIT_TEST(testNoteToMidi);
    CPPUNIT_TEST(testNoteEquality);
    CPPUNIT_TEST(testNoteStates);
    CPPUNIT_TEST(testCellDefaults);
    CPPUNIT_TEST(testPatternDimensions);
    CPPUNIT_TEST(testSongDefaults);
    CPPUNIT_TEST(testWaveformNames);
    CPPUNIT_TEST_SUITE_END();

public:
    void testNoteFrequencyA4() {
        // A4 = MIDI 69 should be exactly 440 Hz.
        CPPUNIT_ASSERT_DOUBLES_EQUAL(440.0f, tracker::kNoteFrequencies[69], 0.01f);
    }

    void testNoteFrequencyC4() {
        // C4 = MIDI 60 should be approximately 261.63 Hz.
        CPPUNIT_ASSERT_DOUBLES_EQUAL(261.63f, tracker::kNoteFrequencies[60], 0.1f);
    }

    void testNoteToMidi() {
        // C-4 should map to MIDI 60.
        tracker::Note c4{tracker::NoteName::C, 4};
        CPPUNIT_ASSERT_EQUAL(60, c4.toMidi());

        // A-4 should map to MIDI 69.
        tracker::Note a4{tracker::NoteName::A, 4};
        CPPUNIT_ASSERT_EQUAL(69, a4.toMidi());

        // C-0 should map to MIDI 12.
        tracker::Note c0{tracker::NoteName::C, 0};
        CPPUNIT_ASSERT_EQUAL(12, c0.toMidi());
    }

    void testNoteEquality() {
        // C++20 defaulted operator== test.
        tracker::Note a{tracker::NoteName::C, 4};
        tracker::Note b{tracker::NoteName::C, 4};
        tracker::Note c{tracker::NoteName::D, 4};
        tracker::Note d{tracker::NoteName::C, 5};

        CPPUNIT_ASSERT(a == b);
        CPPUNIT_ASSERT(!(a == c));
        CPPUNIT_ASSERT(!(a == d));
    }

    void testNoteStates() {
        tracker::Note empty{};
        CPPUNIT_ASSERT(empty.isEmpty());
        CPPUNIT_ASSERT(!empty.isNote());
        CPPUNIT_ASSERT(!empty.isNoteOff());

        tracker::Note noteOff{tracker::NoteName::NoteOff, 0};
        CPPUNIT_ASSERT(!noteOff.isEmpty());
        CPPUNIT_ASSERT(!noteOff.isNote());
        CPPUNIT_ASSERT(noteOff.isNoteOff());

        tracker::Note c4{tracker::NoteName::C, 4};
        CPPUNIT_ASSERT(!c4.isEmpty());
        CPPUNIT_ASSERT(c4.isNote());
        CPPUNIT_ASSERT(!c4.isNoteOff());
    }

    void testCellDefaults() {
        tracker::Cell cell{};
        CPPUNIT_ASSERT(cell.note.isEmpty());
        CPPUNIT_ASSERT_EQUAL(static_cast<uint8_t>(0), cell.instrument);
        CPPUNIT_ASSERT_EQUAL(static_cast<uint8_t>(0xFF), cell.volume);
        CPPUNIT_ASSERT(cell.effect.type == tracker::EffectType::None);
        CPPUNIT_ASSERT_EQUAL(static_cast<uint8_t>(0), cell.effect.param);
    }

    void testPatternDimensions() {
        CPPUNIT_ASSERT_EQUAL(64, tracker::Pattern::kRows);
        CPPUNIT_ASSERT_EQUAL(4, tracker::Pattern::kChannels);

        tracker::Pattern pat{};
        // Verify we can access all cells.
        pat.at(0, 0).note = tracker::Note{tracker::NoteName::C, 4};
        pat.at(63, 3).note = tracker::Note{tracker::NoteName::B, 7};
        CPPUNIT_ASSERT(pat.at(0, 0).note.isNote());
        CPPUNIT_ASSERT(pat.at(63, 3).note.isNote());
    }

    void testSongDefaults() {
        tracker::Song song{};
        CPPUNIT_ASSERT_EQUAL(6, song.speed);
        CPPUNIT_ASSERT_EQUAL(125, song.bpm);
        CPPUNIT_ASSERT_EQUAL(1, song.orderLength);
        CPPUNIT_ASSERT_EQUAL(1, song.patternCount);
        CPPUNIT_ASSERT_EQUAL(128, tracker::Song::kMaxPatterns);
        CPPUNIT_ASSERT_EQUAL(128, tracker::Song::kMaxOrderLength);
    }

    void testWaveformNames() {
        // Verify all 5 waveform names are present and non-null.
        CPPUNIT_ASSERT_EQUAL(5, static_cast<int>(tracker::kWaveformNames.size()));
        for (const auto* name : tracker::kWaveformNames) {
            CPPUNIT_ASSERT(name != nullptr);
            CPPUNIT_ASSERT(name[0] != '\0');
        }
    }
};

CPPUNIT_TEST_SUITE_REGISTRATION(TypesTest);
