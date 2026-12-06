/*
 * Half Life 1 SDK License
 * Copyright(c) Valve Corp
 *
 * DISCLAIMER OF WARRANTIES. THE HALF LIFE 1 SDK AND ANY OTHER MATERIAL
 * DOWNLOADED BY LICENSEE IS PROVIDED "AS IS". VALVE AND ITS SUPPLIERS
 * DISCLAIM ALL WARRANTIES WITH RESPECT TO THE SDK, EITHER EXPRESS OR IMPLIED,
 * INCLUDING, BUT NOT LIMITED TO, IMPLIED WARRANTIES OF MERCHANTABILITY,
 * NON-INFRINGEMENT, TITLE AND FITNESS FOR A PARTICULAR PURPOSE.
 *
 * LIMITATION OF LIABILITY. IN NO EVENT SHALL VALVE OR ITS SUPPLIERS BE LIABLE
 * FOR ANY SPECIAL, INCIDENTAL, INDIRECT, OR CONSEQUENTIAL DAMAGES WHATSOEVER
 * (INCLUDING, WITHOUT LIMITATION, DAMAGES FOR LOSS OF BUSINESS PROFITS,
 * BUSINESS INTERRUPTION, LOSS OF BUSINESS INFORMATION, OR ANY OTHER PECUNIARY
 * LOSS) ARISING OUT OF THE USE OF OR INABILITY TO USE THE ENGINE AND/OR THE
 * SDK, EVEN IF VALVE HAS BEEN ADVISED OF THE POSSIBILITY OF SUCH DAMAGES.
 *
 * For commercial use, contact: sourceengine@valvesoftware.com
 */

#include "util/utf8.hpp"
#include <gtest/gtest.h>
#include <string>
#include <string_view>

namespace {
    using Util::utf8::sanitize;
    using Util::utf8::well_formed_length;

    const std::string replacement{Util::utf8::replacement_character};

    TEST(Utf8Test, WellFormedLengthAcceptsEveryEncodingLength)
    {
        EXPECT_EQ(well_formed_length("a"), 1);
        EXPECT_EQ(well_formed_length("\xD0\xB6"), 2);         // U+0436
        EXPECT_EQ(well_formed_length("\xE2\x82\xAC"), 3);     // U+20AC
        EXPECT_EQ(well_formed_length("\xF0\x9F\x98\x80"), 4); // U+1F600
        EXPECT_EQ(well_formed_length("\xF4\x8F\xBF\xBF"), 4); // U+10FFFF
    }

    TEST(Utf8Test, WellFormedLengthRejectsIllFormedSequences)
    {
        EXPECT_EQ(well_formed_length(""), 0);
        EXPECT_EQ(well_formed_length("\x80"), 0);                        // lone continuation
        EXPECT_EQ(well_formed_length("\xC0\x80"), 0);                    // overlong NUL
        EXPECT_EQ(well_formed_length("\xE0\x80\x80"), 0);                // overlong
        EXPECT_EQ(well_formed_length("\xED\xA0\x80"), 0);                // surrogate U+D800
        EXPECT_EQ(well_formed_length("\xF0\x80\x80\x80"), 0);            // overlong
        EXPECT_EQ(well_formed_length("\xF4\x90\x80\x80"), 0);            // above U+10FFFF
        EXPECT_EQ(well_formed_length("\xF5\x80\x80\x80"), 0);            // invalid lead
        EXPECT_EQ(well_formed_length("\xD0"), 0);                        // truncated
        EXPECT_EQ(well_formed_length(std::string{"\xE2\x82"} + 'a'), 0); // interrupted
    }

    TEST(Utf8Test, SanitizeKeepsValidText)
    {
        const std::string text{"Hello, \xD0\x9C\xD0\xB8\xD1\x80 \xF0\x9F\x98\x80\t!"};
        EXPECT_EQ(sanitize(text), text);
    }

    TEST(Utf8Test, SanitizeReplacesEveryInvalidByte)
    {
        EXPECT_EQ(sanitize(std::string{"a\xFF"} + 'b'), "a" + replacement + "b");
        EXPECT_EQ(sanitize("\xED\xA0\x80"), replacement + replacement + replacement);
        EXPECT_EQ(sanitize(std::string{"\xE0\x80\x80"} + 'x'), replacement + replacement + replacement + "x");
        EXPECT_EQ(sanitize("\xD0"), replacement);
        EXPECT_EQ(sanitize(std::string{"\xD0"} + 'a'), replacement + "a");
    }

    TEST(Utf8Test, SanitizeResultIsAlwaysWellFormed)
    {
        // Every two-byte combination, sanitized, must parse as well-formed UTF-8 again
        for (int first = 0; first < 256; ++first) {
            for (int second = 0; second < 256; ++second) {
                const std::string input{static_cast<char>(first), static_cast<char>(second), '\xBF'};
                const auto output = sanitize(input);

                for (std::size_t position = 0; position < output.size();) {
                    const auto length = well_formed_length(std::string_view{output}.substr(position));
                    ASSERT_GT(length, 0) << first << ' ' << second;
                    position += length;
                }
            }
        }
    }

    TEST(Utf8Test, PrintableCharacters)
    {
        EXPECT_TRUE(Util::utf8::is_printable_char("a"));
        EXPECT_TRUE(Util::utf8::is_printable_char("\xC2\xA0"));         // U+00A0
        EXPECT_TRUE(Util::utf8::is_printable_char("\xD0\xBF"));         // п
        EXPECT_TRUE(Util::utf8::is_printable_char("\xE2\x82\xAC"));     // €
        EXPECT_TRUE(Util::utf8::is_printable_char("\xF0\x9F\x98\x80")); // 😀
        EXPECT_TRUE(Util::utf8::is_printable_char("\xF4\x8F\xBF\xBF")); // U+10FFFF
    }

    TEST(Utf8Test, ControlCharactersAreRejected)
    {
        EXPECT_FALSE(Util::utf8::is_printable_char("\x1B"));
        EXPECT_FALSE(Util::utf8::is_printable_char("\x7F"));
        EXPECT_FALSE(Util::utf8::is_printable_char("\xC2\x85")); // C1 control U+0085
    }

    TEST(Utf8Test, MalformedSequencesAreRejected)
    {
        EXPECT_FALSE(Util::utf8::is_printable_char(""));
        EXPECT_FALSE(Util::utf8::is_printable_char("\xC1\xBF"));         // overlong U+007F
        EXPECT_FALSE(Util::utf8::is_printable_char("\xE0\x80\xAF"));     // overlong '/'
        EXPECT_FALSE(Util::utf8::is_printable_char("\xF0\x80\x80\xAF")); // overlong '/'
        EXPECT_FALSE(Util::utf8::is_printable_char("\xED\xA0\x80"));     // surrogate U+D800
        EXPECT_FALSE(Util::utf8::is_printable_char("\xF4\x90\x80\x80")); // U+110000
        EXPECT_FALSE(Util::utf8::is_printable_char("\xD0"));             // truncated
        EXPECT_FALSE(Util::utf8::is_printable_char("\xD0\x41"));         // bad continuation
        EXPECT_FALSE(Util::utf8::is_printable_char("\xBF"));             // lone continuation
        EXPECT_FALSE(Util::utf8::is_printable_char("ab"));               // two characters
    }

    TEST(Utf8Test, SequenceLength)
    {
        EXPECT_EQ(Util::utf8::sequence_length(0x41), 1U);
        EXPECT_EQ(Util::utf8::sequence_length(0xD0), 2U);
        EXPECT_EQ(Util::utf8::sequence_length(0xE2), 3U);
        EXPECT_EQ(Util::utf8::sequence_length(0xF0), 4U);
        EXPECT_EQ(Util::utf8::sequence_length(0x80), 0U);
        EXPECT_EQ(Util::utf8::sequence_length(0xC0), 0U);
        EXPECT_EQ(Util::utf8::sequence_length(0xF5), 0U);
    }

    TEST(Utf8Test, CharacterBoundaries)
    {
        const std::string_view text = "a\xD0\xBF\xE2\x82\xAC"; // "aп€"

        EXPECT_EQ(Util::utf8::next_char(text, 0), 1U);
        EXPECT_EQ(Util::utf8::next_char(text, 1), 3U);
        EXPECT_EQ(Util::utf8::next_char(text, 3), 6U);
        EXPECT_EQ(Util::utf8::next_char(text, 6), 6U);
        EXPECT_EQ(Util::utf8::previous_char(text, 6), 3U);
        EXPECT_EQ(Util::utf8::previous_char(text, 3), 1U);
        EXPECT_EQ(Util::utf8::previous_char(text, 1), 0U);
        EXPECT_EQ(Util::utf8::char_count(text), 3U);
    }
}
