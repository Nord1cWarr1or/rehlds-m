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

#include "view/escape_sequence.hpp"
#include <gtest/gtest.h>
#include <cstddef>
#include <string_view>
#include <utility>

namespace {
    using View::EscapeKey;

    /// Feeds the bytes after ESC to the decoder; returns the key and the number of unread bytes.
    std::pair<EscapeKey, std::size_t> decode(const std::string_view bytes)
    {
        std::size_t position = 0;

        const auto key = View::decode_escape_sequence([&]() -> int {
            return (position < bytes.size()) ? static_cast<unsigned char>(bytes[position++]) : -1;
        });

        return {key, bytes.size() - position};
    }

    TEST(EscapeSequenceTest, ArrowKeys)
    {
        EXPECT_EQ(decode("[A").first, EscapeKey::up);
        EXPECT_EQ(decode("[B").first, EscapeKey::down);
        EXPECT_EQ(decode("[C").first, EscapeKey::right);
        EXPECT_EQ(decode("[D").first, EscapeKey::left);
        EXPECT_EQ(decode("OA").first, EscapeKey::up);
        EXPECT_EQ(decode("OD").first, EscapeKey::left);
    }

    TEST(EscapeSequenceTest, HomeAndEndInAllCommonForms)
    {
        for (const auto* const home : {"[H", "OH", "[1~", "[7~"}) {
            EXPECT_EQ(decode(home).first, EscapeKey::home) << home;
        }

        for (const auto* const end : {"[F", "OF", "[4~", "[8~"}) {
            EXPECT_EQ(decode(end).first, EscapeKey::end) << end;
        }
    }

    TEST(EscapeSequenceTest, DeleteAndCtrlDelete)
    {
        EXPECT_EQ(decode("[3~").first, EscapeKey::delete_char);
        EXPECT_EQ(decode("[3;5~").first, EscapeKey::kill_word_right);
        EXPECT_EQ(decode("[3;3~").first, EscapeKey::kill_word_right);
        EXPECT_EQ(decode("[3;2~").first, EscapeKey::delete_char);
    }

    TEST(EscapeSequenceTest, WordMovesWithCtrlOrAlt)
    {
        EXPECT_EQ(decode("[1;5C").first, EscapeKey::word_right);
        EXPECT_EQ(decode("[1;5D").first, EscapeKey::word_left);
        EXPECT_EQ(decode("[1;3C").first, EscapeKey::word_right);
        EXPECT_EQ(decode("[5D").first, EscapeKey::word_left);
        EXPECT_EQ(decode("Oc").first, EscapeKey::word_right);
        EXPECT_EQ(decode("Od").first, EscapeKey::word_left);
        EXPECT_EQ(decode("[1;2C").first, EscapeKey::right);
    }

    TEST(EscapeSequenceTest, ReadlineAltCombinations)
    {
        EXPECT_EQ(decode("b").first, EscapeKey::word_left);
        EXPECT_EQ(decode("f").first, EscapeKey::word_right);
        EXPECT_EQ(decode("d").first, EscapeKey::kill_word_right);
        EXPECT_EQ(decode("\x7F").first, EscapeKey::kill_word_left);
    }

    TEST(EscapeSequenceTest, LoneEscapeConsumesNothing)
    {
        EXPECT_EQ(decode(""), std::make_pair(EscapeKey::none, std::size_t{0}));
    }

    TEST(EscapeSequenceTest, UnsupportedSequencesAreConsumedWhole)
    {
        EXPECT_EQ(decode("[15~"), std::make_pair(EscapeKey::none, std::size_t{0})); // F5
        EXPECT_EQ(decode("[[A"), std::make_pair(EscapeKey::none, std::size_t{0}));  // Linux console F1
        EXPECT_EQ(decode("[1;5Px"), std::make_pair(EscapeKey::none, std::size_t{1}));
    }

    TEST(EscapeSequenceTest, IncompleteSequenceIsIgnored)
    {
        EXPECT_EQ(decode("[1;").first, EscapeKey::none);
        EXPECT_EQ(decode("[").first, EscapeKey::none);
    }
}
