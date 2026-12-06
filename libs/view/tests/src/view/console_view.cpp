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

#ifndef _WIN32

  #include "view/console_view.hpp"
  #include <gtest/gtest.h>
  #include <memory>
  #include <sstream>
  #include <string>

namespace {
    using View::InputLine;

    class ConsoleViewTest : public testing::Test {
      protected:
        std::ostringstream stream{};
        std::shared_ptr<View::InputLineEditor> editor{std::make_shared<View::InputLineEditor>(stream)};
        View::ConsoleView view{editor};
    };

    TEST_F(ConsoleViewTest, OutputGoesThroughTheEditor)
    {
        editor->apply(&InputLine::insert, "cmd");
        stream.str("");

        view.print("engine line\n");
        view.write_log("log line\n");

        const auto output = stream.str();
        EXPECT_NE(output.find("engine line\n"), std::string::npos);
        EXPECT_NE(output.find("log line\n"), std::string::npos);
        EXPECT_EQ(output.substr(output.size() - 4), "\rcmd");
        EXPECT_EQ(editor->line(), "cmd");
    }

    TEST_F(ConsoleViewTest, FragmentedEchoIsAssembledIntoOneLine)
    {
        editor->apply(&InputLine::insert, "x");

        view.print("Executing ");
        view.print("Admins ");
        view.print("File");
        view.print("\n");

        EXPECT_NE(stream.str().find("Executing Admins File\n"), std::string::npos);
        EXPECT_EQ(editor->line(), "x");
    }
}

#endif
