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

#include "view/utf8.hpp"
#include <gtest/gtest.h>

namespace {
    using namespace View;

    TEST(Utf8Test, PrintableCharacters)
    {
        EXPECT_TRUE(utf8::is_printable_char("a"));
        EXPECT_TRUE(utf8::is_printable_char("\xC2\xA0"));         // U+00A0
        EXPECT_TRUE(utf8::is_printable_char("\xD0\xBF"));         // п
        EXPECT_TRUE(utf8::is_printable_char("\xE2\x82\xAC"));     // €
        EXPECT_TRUE(utf8::is_printable_char("\xF0\x9F\x98\x80")); // 😀
        EXPECT_TRUE(utf8::is_printable_char("\xF4\x8F\xBF\xBF")); // U+10FFFF
    }

    TEST(Utf8Test, ControlCharactersAreRejected)
    {
        EXPECT_FALSE(utf8::is_printable_char("\x1B"));
        EXPECT_FALSE(utf8::is_printable_char("\x7F"));
        EXPECT_FALSE(utf8::is_printable_char("\xC2\x85")); // C1 control U+0085
    }

    TEST(Utf8Test, MalformedSequencesAreRejected)
    {
        EXPECT_FALSE(utf8::is_printable_char(""));
        EXPECT_FALSE(utf8::is_printable_char("\xC1\xBF"));         // overlong U+007F
        EXPECT_FALSE(utf8::is_printable_char("\xE0\x80\xAF"));     // overlong '/'
        EXPECT_FALSE(utf8::is_printable_char("\xF0\x80\x80\xAF")); // overlong '/'
        EXPECT_FALSE(utf8::is_printable_char("\xED\xA0\x80"));     // surrogate U+D800
        EXPECT_FALSE(utf8::is_printable_char("\xF4\x90\x80\x80")); // U+110000
        EXPECT_FALSE(utf8::is_printable_char("\xD0"));             // truncated
        EXPECT_FALSE(utf8::is_printable_char("\xD0\x41"));         // bad continuation
        EXPECT_FALSE(utf8::is_printable_char("\xBF"));             // lone continuation
        EXPECT_FALSE(utf8::is_printable_char("ab"));               // two characters
    }

    TEST(Utf8Test, SequenceLength)
    {
        EXPECT_EQ(utf8::sequence_length(0x41), 1U);
        EXPECT_EQ(utf8::sequence_length(0xD0), 2U);
        EXPECT_EQ(utf8::sequence_length(0xE2), 3U);
        EXPECT_EQ(utf8::sequence_length(0xF0), 4U);
        EXPECT_EQ(utf8::sequence_length(0x80), 0U);
        EXPECT_EQ(utf8::sequence_length(0xC0), 0U);
        EXPECT_EQ(utf8::sequence_length(0xF5), 0U);
    }

    TEST(Utf8Test, CharacterBoundaries)
    {
        const std::string_view text = "a\xD0\xBF\xE2\x82\xAC"; // "aп€"

        EXPECT_EQ(utf8::next_char(text, 0), 1U);
        EXPECT_EQ(utf8::next_char(text, 1), 3U);
        EXPECT_EQ(utf8::next_char(text, 3), 6U);
        EXPECT_EQ(utf8::next_char(text, 6), 6U);
        EXPECT_EQ(utf8::previous_char(text, 6), 3U);
        EXPECT_EQ(utf8::previous_char(text, 3), 1U);
        EXPECT_EQ(utf8::previous_char(text, 1), 0U);
        EXPECT_EQ(utf8::char_count(text), 3U);
    }
}
