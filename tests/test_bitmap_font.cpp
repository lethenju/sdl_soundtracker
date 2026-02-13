/**
 * @file test_bitmap_font.cpp
 * @brief CppUnit tests for the constexpr bitmap font in BitmapFont.h.
 *
 * Validates that all printable ASCII characters have defined glyphs,
 * that the space glyph is all zeros, and that out-of-range lookups
 * fall back to the space glyph safely.
 */

#include <cppunit/TestFixture.h>
#include <cppunit/extensions/HelperMacros.h>
#include "engine/BitmapFont.h"

class BitmapFontTest : public CppUnit::TestFixture {
    CPPUNIT_TEST_SUITE(BitmapFontTest);
    CPPUNIT_TEST(testGlyphCount);
    CPPUNIT_TEST(testSpaceIsEmpty);
    CPPUNIT_TEST(testLetterAHasPixels);
    CPPUNIT_TEST(testAllPrintableASCII);
    CPPUNIT_TEST(testOutOfRangeFallback);
    CPPUNIT_TEST(testDigitsHavePixels);
    CPPUNIT_TEST_SUITE_END();

public:
    void testGlyphCount() {
        // 95 glyphs: ASCII 32 (space) through 126 (~).
        CPPUNIT_ASSERT_EQUAL(95, BitmapFont::kGlyphCount);
        CPPUNIT_ASSERT_EQUAL(95, static_cast<int>(BitmapFont::glyphs.size()));
    }

    void testSpaceIsEmpty() {
        // The space character (ASCII 32) should have all zero bytes.
        const auto& space = BitmapFont::getGlyph(' ');
        for (int i = 0; i < 8; ++i) {
            CPPUNIT_ASSERT_EQUAL(static_cast<uint8_t>(0), space[i]);
        }
    }

    void testLetterAHasPixels() {
        // 'A' should have non-zero data (it's a visible character).
        const auto& glyphA = BitmapFont::getGlyph('A');
        bool hasPixels = false;
        for (int i = 0; i < 8; ++i) {
            if (glyphA[i] != 0) hasPixels = true;
        }
        CPPUNIT_ASSERT(hasPixels);

        // Verify specific known values for 'A':
        // Row 0: 0x18 = ..##....
        CPPUNIT_ASSERT_EQUAL(static_cast<uint8_t>(0x18), glyphA[0]);
    }

    void testAllPrintableASCII() {
        // Every printable character (33-126, excluding space) should have
        // at least one non-zero byte in its glyph.
        for (char ch = '!'; ch <= '~'; ++ch) {
            const auto& glyph = BitmapFont::getGlyph(ch);
            bool hasPixels = false;
            for (int i = 0; i < 8; ++i) {
                if (glyph[i] != 0) {
                    hasPixels = true;
                    break;
                }
            }
            char msg[64];
            std::snprintf(msg, sizeof(msg), "Glyph for '%c' (ASCII %d) has no pixels", ch, ch);
            CPPUNIT_ASSERT_MESSAGE(msg, hasPixels);
        }
    }

    void testOutOfRangeFallback() {
        // Characters outside [32, 126] should return the space glyph.
        const auto& spaceGlyph = BitmapFont::getGlyph(' ');

        // Test with control character (ASCII 0)
        const auto& nullGlyph = BitmapFont::getGlyph('\0');
        for (int i = 0; i < 8; ++i) {
            CPPUNIT_ASSERT_EQUAL(spaceGlyph[i], nullGlyph[i]);
        }

        // Test with DEL (ASCII 127)
        const auto& delGlyph = BitmapFont::getGlyph(127);
        for (int i = 0; i < 8; ++i) {
            CPPUNIT_ASSERT_EQUAL(spaceGlyph[i], delGlyph[i]);
        }
    }

    void testDigitsHavePixels() {
        // All digits 0-9 must have visible glyphs (critical for tracker display).
        for (char ch = '0'; ch <= '9'; ++ch) {
            const auto& glyph = BitmapFont::getGlyph(ch);
            bool hasPixels = false;
            for (int i = 0; i < 8; ++i) {
                if (glyph[i] != 0) hasPixels = true;
            }
            CPPUNIT_ASSERT(hasPixels);
        }
    }
};

CPPUNIT_TEST_SUITE_REGISTRATION(BitmapFontTest);
