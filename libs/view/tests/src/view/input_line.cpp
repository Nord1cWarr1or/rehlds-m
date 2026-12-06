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

#include "view/input_line.hpp"
#include <gtest/gtest.h>

namespace {
    View::InputLine make_line(const std::string_view text, const std::string::size_type cursor)
    {
        View::InputLine line{};
        line.insert(text);

        while (line.cursor() > cursor) {
            line.move_left();
        }

        return line;
    }

    TEST(InputLineTest, InsertAtCursor)
    {
        auto line = make_line("ac", 1);

        EXPECT_TRUE(line.insert("b"));
        EXPECT_EQ(line.text(), "abc");
        EXPECT_EQ(line.cursor(), 2U);
    }

    TEST(InputLineTest, InsertEmptyTextChangesNothing)
    {
        auto line = make_line("abc", 1);

        EXPECT_FALSE(line.insert(""));
        EXPECT_EQ(line.text(), "abc");
        EXPECT_EQ(line.cursor(), 1U);
    }

    TEST(InputLineTest, BackspaceRemovesCharBeforeCursor)
    {
        auto line = make_line("abc", 2);

        EXPECT_TRUE(line.backspace());
        EXPECT_EQ(line.text(), "ac");
        EXPECT_EQ(line.cursor(), 1U);
    }

    TEST(InputLineTest, BackspaceAtLineStartChangesNothing)
    {
        auto line = make_line("abc", 0);

        EXPECT_FALSE(line.backspace());
        EXPECT_EQ(line.text(), "abc");
    }

    TEST(InputLineTest, EraseRemovesCharAtCursor)
    {
        auto line = make_line("abc", 1);

        EXPECT_TRUE(line.erase());
        EXPECT_EQ(line.text(), "ac");
        EXPECT_EQ(line.cursor(), 1U);
    }

    TEST(InputLineTest, EraseAtLineEndChangesNothing)
    {
        auto line = make_line("abc", 3);

        EXPECT_FALSE(line.erase());
        EXPECT_EQ(line.text(), "abc");
    }

    TEST(InputLineTest, MovesStopAtLineBounds)
    {
        auto line = make_line("ab", 0);

        EXPECT_FALSE(line.move_left());
        EXPECT_FALSE(line.move_home());
        EXPECT_TRUE(line.move_right());
        EXPECT_EQ(line.cursor(), 1U);
        EXPECT_TRUE(line.move_end());
        EXPECT_EQ(line.cursor(), 2U);
        EXPECT_FALSE(line.move_right());
        EXPECT_FALSE(line.move_end());
        EXPECT_TRUE(line.move_home());
        EXPECT_EQ(line.cursor(), 0U);
    }

    TEST(InputLineTest, AssignReplacesTextAndMovesCursorToEnd)
    {
        auto line = make_line("abc", 1);

        EXPECT_TRUE(line.assign("status"));
        EXPECT_EQ(line.text(), "status");
        EXPECT_EQ(line.cursor(), 6U);
        EXPECT_FALSE(line.assign("status"));
    }

    TEST(InputLineTest, TakeReturnsTextAndClearsLine)
    {
        auto line = make_line("map de_dust2", 3);

        EXPECT_EQ(line.take(), "map de_dust2");
        EXPECT_TRUE(line.empty());
        EXPECT_EQ(line.cursor(), 0U);
    }

    TEST(InputLineTest, WordLeftSkipsSpacesThenTheWord)
    {
        auto line = make_line("map  de_dust2  ", 15);

        EXPECT_TRUE(line.move_word_left());
        EXPECT_EQ(line.cursor(), 5U);
        EXPECT_TRUE(line.move_word_left());
        EXPECT_EQ(line.cursor(), 0U);
        EXPECT_FALSE(line.move_word_left());
    }

    TEST(InputLineTest, WordRightStopsAtTheEndOfTheNextWord)
    {
        auto line = make_line("map\tde_dust2 x", 0);

        EXPECT_TRUE(line.move_word_right());
        EXPECT_EQ(line.cursor(), 3U);
        EXPECT_TRUE(line.move_word_right());
        EXPECT_EQ(line.cursor(), 12U);
        EXPECT_TRUE(line.move_word_right());
        EXPECT_EQ(line.cursor(), 14U);
        EXPECT_FALSE(line.move_word_right());
    }

    TEST(InputLineTest, KillWordLeftRemovesTheWordAndTrailingSpaces)
    {
        auto line = make_line("sv_gravity 800  ", 16);

        EXPECT_TRUE(line.kill_word_left());
        EXPECT_EQ(line.text(), "sv_gravity ");
        EXPECT_EQ(line.cursor(), 11U);
    }

    TEST(InputLineTest, KillWordLeftInsideAWordRemovesItsBeginning)
    {
        auto line = make_line("sv_gravity", 3);

        EXPECT_TRUE(line.kill_word_left());
        EXPECT_EQ(line.text(), "gravity");
        EXPECT_EQ(line.cursor(), 0U);
    }

    TEST(InputLineTest, KillWordRightRemovesLeadingSpacesAndTheWord)
    {
        auto line = make_line("say  hello world", 3);

        EXPECT_TRUE(line.kill_word_right());
        EXPECT_EQ(line.text(), "say world");
        EXPECT_EQ(line.cursor(), 3U);
    }

    TEST(InputLineTest, WordKillsAtLineBoundsChangeNothing)
    {
        auto line = make_line("abc", 0);

        EXPECT_FALSE(line.kill_word_left());
        line.move_end();
        EXPECT_FALSE(line.kill_word_right());
        EXPECT_EQ(line.text(), "abc");
    }

    TEST(InputLineTest, EditingStepsOverWholeUtf8Characters)
    {
        View::InputLine line{};
        line.insert("\xD0\xBF\xD1\x80\xD0\xB8"); // "при"

        EXPECT_TRUE(line.move_left());
        EXPECT_EQ(line.cursor(), 4U);
        EXPECT_TRUE(line.backspace());
        EXPECT_EQ(line.text(), "\xD0\xBF\xD0\xB8"); // "пи"
        EXPECT_EQ(line.cursor(), 2U);
        EXPECT_TRUE(line.erase());
        EXPECT_EQ(line.text(), "\xD0\xBF"); // "п"
    }

    TEST(InputLineTest, WordOperationsWorkWithUtf8Words)
    {
        View::InputLine line{};
        line.insert("say \xD0\xBF\xD1\x80\xD0\xB8\xD0\xB2\xD0\xB5\xD1\x82"); // "say привет"

        EXPECT_TRUE(line.kill_word_left());
        EXPECT_EQ(line.text(), "say ");
    }
}
