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

#include "view/input_line_editor.hpp"
#include <gtest/gtest.h>
#include <sstream>
#include <string>

namespace {
    using View::InputLine;

    class InputLineEditorTest : public testing::Test {
      protected:
        /// Returns the output written since the last call.
        std::string take_output()
        {
            auto output = stream.str();
            stream.str("");

            return output;
        }

        std::ostringstream stream{};
        View::InputLineEditor editor{stream};
    };

    TEST_F(InputLineEditorTest, TypingRedrawsTheLine)
    {
        editor.apply(&InputLine::insert, "a");
        editor.apply(&InputLine::insert, "b");

        EXPECT_EQ(editor.line(), "ab");
        EXPECT_EQ(take_output(), "\ra\rab");
    }

    TEST_F(InputLineEditorTest, CursorIsPlacedByReprintingTheTextBeforeIt)
    {
        editor.apply(&InputLine::insert, "abc");
        take_output();

        editor.apply(&InputLine::move_left);

        EXPECT_EQ(take_output(), "\rabc\rab");
    }

    TEST_F(InputLineEditorTest, ShorterLineIsPaddedWithSpaces)
    {
        editor.apply(&InputLine::insert, "abc");
        take_output();

        editor.apply(&InputLine::backspace);

        EXPECT_EQ(take_output(), "\rab \rab");
    }

    TEST_F(InputLineEditorTest, NoOutputWhenNothingChanges)
    {
        editor.apply(&InputLine::move_left);
        editor.apply(&InputLine::backspace);

        EXPECT_EQ(take_output(), "");
    }

    TEST_F(InputLineEditorTest, SubmitLineReturnsTextAndStartsANewLine)
    {
        editor.apply(&InputLine::insert, "status");
        take_output();

        EXPECT_EQ(editor.submit_line(), "status");
        EXPECT_EQ(take_output(), "\n");
        EXPECT_EQ(editor.line(), "");
    }

    TEST_F(InputLineEditorTest, SubmitLineWithCursorInsideKeepsTheWholeLineVisible)
    {
        editor.apply(&InputLine::insert, "status");
        editor.apply(&InputLine::move_home);
        take_output();

        EXPECT_EQ(editor.submit_line(), "status");
        EXPECT_EQ(take_output(), "\rstatus\n");
    }

    TEST_F(InputLineEditorTest, OutputWithoutInputLineIsWrittenAsIs)
    {
        editor.write_output("first ");
        editor.write_output("second\n");

        EXPECT_EQ(take_output(), "first second\n");
    }

    TEST_F(InputLineEditorTest, OutputErasesAndRedrawsTheInputLine)
    {
        editor.apply(&InputLine::insert, "cmd");
        editor.apply(&InputLine::move_left);
        take_output();

        editor.write_output("log line\n");

        EXPECT_EQ(take_output(), "\r   \rlog line\n\rcmd\rcm");
        EXPECT_EQ(editor.line(), "cmd");
    }

    TEST_F(InputLineEditorTest, SuspendedOutputKeepsTheInputLine)
    {
        editor.apply(&InputLine::insert, "ab");
        take_output();

        editor.with_suspended([this] {
            stream << "list\n";
        });

        EXPECT_EQ(take_output(), "\r  \rlist\n\rab");
    }

    TEST_F(InputLineEditorTest, Utf8CharactersTakeOneColumnEach)
    {
        editor.apply(&InputLine::insert, "\xD0\xBF\xD1\x80"); // "пр"
        take_output();

        editor.apply(&InputLine::backspace);

        EXPECT_EQ(take_output(), "\r\xD0\xBF \r\xD0\xBF");
    }

    TEST_F(InputLineEditorTest, FragmentedOutputWithoutInputLineIsWrittenAsIs)
    {
        editor.write_output("Executing ");
        editor.write_output("Admins ");
        editor.write_output("File");
        editor.write_output("\n");

        EXPECT_EQ(take_output(), "Executing Admins File\n");
    }

    TEST_F(InputLineEditorTest, PartialOutputIsDrawnInFrontOfTheInputLine)
    {
        editor.write_output("Executing ");
        take_output();

        editor.apply(&InputLine::insert, "s");

        EXPECT_EQ(take_output(), "\rExecuting s");
    }

    TEST_F(InputLineEditorTest, PartialOutputIsCompletedAboveTheInputLine)
    {
        editor.apply(&InputLine::insert, "cmd");
        editor.write_output("Executing ");
        take_output();

        editor.write_output("File\n");

        // "Executing cmd" is erased, the completed line written, the input line drawn again
        EXPECT_EQ(take_output(), "\r" + std::string(13, ' ') + "\rExecuting File\n\rcmd");
    }

    TEST_F(InputLineEditorTest, CursorPlacementAccountsForPartialOutput)
    {
        editor.write_output("> ");
        editor.apply(&InputLine::insert, "ab");
        take_output();

        editor.apply(&InputLine::move_left);

        EXPECT_EQ(take_output(), "\r> ab\r> a");
    }

    TEST_F(InputLineEditorTest, SubmittedCommandLeavesPartialOutputForTheNextRow)
    {
        editor.write_output("Executing ");
        editor.apply(&InputLine::insert, "cmd");
        take_output();

        EXPECT_EQ(editor.submit_line(), "cmd");
        EXPECT_EQ(take_output(), "\r" + std::string(13, ' ') + "\rcmd\n\rExecuting ");
    }

    TEST_F(InputLineEditorTest, TabsInPartialOutputAreCountedToTheNextTabStop)
    {
        editor.write_output("a\t");
        editor.apply(&InputLine::insert, "b");
        take_output();

        editor.apply(&InputLine::backspace);

        // "a<tab>b" spans 9 columns, "a<tab>" spans 8: one column is blanked
        EXPECT_EQ(take_output(), "\ra\t \ra\t");
    }

    TEST_F(InputLineEditorTest, OverlongPartialOutputIsWrittenAsALine)
    {
        const auto chunk = std::string(100, 'x');

        editor.write_output(chunk);
        editor.write_output(chunk);
        editor.apply(&InputLine::insert, "a");

        EXPECT_EQ(take_output(), chunk + chunk + "\n\ra");
    }
}
