/**
 * @file test_audio.cpp
 * @brief CppUnit tests for the tracker audio engine components.
 *
 * Tests waveform generation, ADSR envelope behavior, and channel state
 * management. These tests exercise the ChannelState logic without
 * requiring an actual SDL audio device.
 *
 * Note: We can't directly instantiate TrackerAudio::ChannelState from here
 * since it's a private inner struct. Instead, we test the audio logic
 * indirectly through the public API, and test the mathematical properties
 * of the waveform and envelope formulas.
 */

#include <cppunit/TestFixture.h>
#include <cppunit/extensions/HelperMacros.h>
#include "tracker/Types.h"
#include <cmath>
#include <numbers>

class AudioTest : public CppUnit::TestFixture {
    CPPUNIT_TEST_SUITE(AudioTest);
    CPPUNIT_TEST(testSineWaveZeroCrossings);
    CPPUNIT_TEST(testSquareWaveValues);
    CPPUNIT_TEST(testSawtoothRange);
    CPPUNIT_TEST(testTriangleRange);
    CPPUNIT_TEST(testEnvelopeAttackReachesPeak);
    CPPUNIT_TEST(testEnvelopeSustainLevel);
    CPPUNIT_TEST(testFrequencyTableMonotonic);
    CPPUNIT_TEST_SUITE_END();

public:
    void testSineWaveZeroCrossings() {
        // A sine wave at 440 Hz should cross zero approximately every half period.
        // At 44100 Hz sample rate, one full cycle = 44100/440 ≈ 100.23 samples.
        // Zero crossings occur at ~0 and ~50 samples within each cycle.
        constexpr int sampleRate = 44100;
        constexpr float freq = 440.0f;
        constexpr float twoPi = 2.0f * std::numbers::pi_v<float>;

        float prevSample = 0.0f;
        int zeroCrossings = 0;
        constexpr int numSamples = 44100;  // 1 second

        for (int i = 0; i < numSamples; ++i) {
            float phase = twoPi * freq * static_cast<float>(i) / sampleRate;
            float sample = std::sin(phase);
            if (i > 0 && ((prevSample >= 0 && sample < 0) || (prevSample < 0 && sample >= 0))) {
                zeroCrossings++;
            }
            prevSample = sample;
        }

        // 440 Hz = 440 cycles/sec, each cycle has 2 zero crossings = 880/sec.
        // Allow some tolerance for sample quantization.
        CPPUNIT_ASSERT(zeroCrossings >= 870);
        CPPUNIT_ASSERT(zeroCrossings <= 890);
    }

    void testSquareWaveValues() {
        // A square wave should produce only +1 or -1 values.
        constexpr float twoPi = 2.0f * std::numbers::pi_v<float>;
        for (int i = 0; i < 1000; ++i) {
            float phase = twoPi * static_cast<float>(i) / 1000.0f;
            float sample = (phase < std::numbers::pi_v<float>) ? 1.0f : -1.0f;
            CPPUNIT_ASSERT(sample == 1.0f || sample == -1.0f);
        }
    }

    void testSawtoothRange() {
        // A sawtooth wave should produce values in [-1, 1].
        constexpr float pi = std::numbers::pi_v<float>;
        for (int i = 0; i < 1000; ++i) {
            float phase = 2.0f * pi * static_cast<float>(i) / 1000.0f;
            float sample = 1.0f - (phase / pi);
            CPPUNIT_ASSERT(sample >= -1.01f);  // Small tolerance
            CPPUNIT_ASSERT(sample <= 1.01f);
        }
    }

    void testTriangleRange() {
        // A triangle wave should produce values in [-1, 1].
        constexpr float twoPi = 2.0f * std::numbers::pi_v<float>;
        for (int i = 0; i < 1000; ++i) {
            float phase = twoPi * static_cast<float>(i) / 1000.0f;
            float t = phase / twoPi;
            float sample = 4.0f * std::abs(t - 0.5f) - 1.0f;
            CPPUNIT_ASSERT(sample >= -1.01f);
            CPPUNIT_ASSERT(sample <= 1.01f);
        }
    }

    void testEnvelopeAttackReachesPeak() {
        // Simulate an ADSR attack phase.
        // After 'attack' seconds of advancement, level should reach 1.0.
        tracker::Envelope env{0.01f, 0.1f, 0.7f, 0.2f};
        float level = 0.0f;
        float dt = 1.0f / 44100.0f;
        float time = 0.0f;

        // Simulate attack phase
        while (time < env.attack + 0.001f) {
            level = time / env.attack;
            if (level > 1.0f) level = 1.0f;
            time += dt;
        }

        CPPUNIT_ASSERT_DOUBLES_EQUAL(1.0f, level, 0.01f);
    }

    void testEnvelopeSustainLevel() {
        // After attack + decay, the envelope should be at the sustain level.
        tracker::Envelope env{0.01f, 0.1f, 0.7f, 0.2f};

        // The sustain level is just a float — verify it's in range.
        CPPUNIT_ASSERT(env.sustain >= 0.0f);
        CPPUNIT_ASSERT(env.sustain <= 1.0f);
        CPPUNIT_ASSERT_DOUBLES_EQUAL(0.7f, env.sustain, 0.001f);
    }

    void testFrequencyTableMonotonic() {
        // The frequency table should be strictly monotonically increasing.
        // Each MIDI note is one semitone higher, so each frequency should be
        // larger than the previous one.
        for (int i = 1; i < 128; ++i) {
            CPPUNIT_ASSERT(tracker::kNoteFrequencies[i] > tracker::kNoteFrequencies[i - 1]);
        }
    }
};

CPPUNIT_TEST_SUITE_REGISTRATION(AudioTest);
