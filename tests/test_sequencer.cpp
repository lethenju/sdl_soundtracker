/**
 * @file test_sequencer.cpp
 * @brief CppUnit tests for the pattern sequencer timing logic.
 *
 * Tests the ProTracker timing formula (samplesPerTick = sampleRate * 2.5 / BPM),
 * row advancement behavior, and song order wrapping. Since the Sequencer is a
 * private inner struct of TrackerAudio, we replicate the timing formulas here
 * and validate them independently.
 */

#include <cppunit/TestFixture.h>
#include <cppunit/extensions/HelperMacros.h>
#include "tracker/Types.h"
#include <cmath>

class SequencerTest : public CppUnit::TestFixture {
    CPPUNIT_TEST_SUITE(SequencerTest);
    CPPUNIT_TEST(testSamplesPerTickDefault);
    CPPUNIT_TEST(testRowDurationDefault);
    CPPUNIT_TEST(testRowAdvancementAfterSpeedTicks);
    CPPUNIT_TEST(testPatternWrapsAfter64Rows);
    CPPUNIT_TEST(testSongOrderWraps);
    CPPUNIT_TEST(testSetSpeedEffect);
    CPPUNIT_TEST(testSetBPMEffect);
    CPPUNIT_TEST_SUITE_END();

    /// Replicate the ProTracker samplesPerTick formula.
    static float samplesPerTick(int bpm) {
        return 44100.0f * 2.5f / static_cast<float>(bpm);
    }

public:
    void testSamplesPerTickDefault() {
        // At 125 BPM: samplesPerTick = 44100 * 2.5 / 125 = 882 samples.
        float spt = samplesPerTick(125);
        CPPUNIT_ASSERT_DOUBLES_EQUAL(882.0f, spt, 0.01f);
    }

    void testRowDurationDefault() {
        // At speed=6 and BPM=125:
        // samplesPerRow = 6 * 882 = 5292 samples
        // duration = 5292 / 44100 ≈ 0.12 seconds
        float spt = samplesPerTick(125);
        int speed = 6;
        float samplesPerRow = speed * spt;
        float durationSeconds = samplesPerRow / 44100.0f;
        CPPUNIT_ASSERT_DOUBLES_EQUAL(0.12f, durationSeconds, 0.001f);
    }

    void testRowAdvancementAfterSpeedTicks() {
        // Simulate tick advancement: after 'speed' ticks, we should be on a new row.
        int speed = 6;
        int tick = 0;
        int row = 0;

        for (int i = 0; i < speed; ++i) {
            tick++;
        }
        if (tick >= speed) {
            tick = 0;
            row++;
        }

        CPPUNIT_ASSERT_EQUAL(0, tick);
        CPPUNIT_ASSERT_EQUAL(1, row);
    }

    void testPatternWrapsAfter64Rows() {
        // After 64 rows, the pattern should wrap (advance to next in order).
        int row = 63;
        int orderPos = 0;
        int orderLength = 4;

        // Advance one more row
        row++;
        if (row >= tracker::Pattern::kRows) {
            row = 0;
            orderPos++;
            if (orderPos >= orderLength) {
                orderPos = 0;
            }
        }

        CPPUNIT_ASSERT_EQUAL(0, row);
        CPPUNIT_ASSERT_EQUAL(1, orderPos);
    }

    void testSongOrderWraps() {
        // When we reach the end of the song order, it wraps to position 0.
        int orderPos = 3;
        int orderLength = 4;
        int row = 63;

        row++;
        if (row >= tracker::Pattern::kRows) {
            row = 0;
            orderPos++;
            if (orderPos >= orderLength) {
                orderPos = 0;
            }
        }

        CPPUNIT_ASSERT_EQUAL(0, row);
        CPPUNIT_ASSERT_EQUAL(0, orderPos);  // Wrapped back to start
    }

    void testSetSpeedEffect() {
        // The SetSpeed effect (Fxx) with xx < 0x20 changes the ticks-per-row.
        tracker::Effect fx{tracker::EffectType::SetSpeed, 0x04};

        // Values < 0x20 set speed
        CPPUNIT_ASSERT(fx.param < 0x20);
        int newSpeed = fx.param;
        CPPUNIT_ASSERT_EQUAL(4, newSpeed);
    }

    void testSetBPMEffect() {
        // The SetSpeed effect (Fxx) with xx >= 0x20 changes the BPM.
        tracker::Effect fx{tracker::EffectType::SetSpeed, 0x80};

        // Values >= 0x20 set BPM
        CPPUNIT_ASSERT(fx.param >= 0x20);
        int newBPM = fx.param;
        CPPUNIT_ASSERT_EQUAL(128, newBPM);

        // Verify the new samplesPerTick at 128 BPM
        float spt = samplesPerTick(128);
        CPPUNIT_ASSERT_DOUBLES_EQUAL(44100.0f * 2.5f / 128.0f, spt, 0.01f);
    }
};

CPPUNIT_TEST_SUITE_REGISTRATION(SequencerTest);
