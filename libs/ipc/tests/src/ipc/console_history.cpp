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
 * BUSINESS INTERRUPTION, LOSS OF BUSINESS INFORMATION, OR OTHER PECUNIARY
 * LOSS) ARISING OUT OF THE USE OF OR INABILITY TO USE THE ENGINE AND/OR THE
 * SDK, EVEN IF VALVE HAS BEEN ADVISED OF THE POSSIBILITY OF SUCH DAMAGES.
 *
 * For commercial use, contact: sourceengine@valvesoftware.com
 */

#include "ipc/console_history.hpp"
#include <gtest/gtest.h>
#include <string>
#include <thread>
#include <vector>

namespace {
    TEST(ConsoleHistoryTest, AssemblesFragmentsIntoCompleteLines)
    {
        Ipc::ConsoleHistory history{};
        history.append_chunk("hel");
        history.append_chunk("lo wor");
        history.append_chunk("ld\n");

        const auto slice = history.read(std::nullopt, 10);
        ASSERT_EQ(slice.lines.size(), 1);
        EXPECT_EQ(slice.lines[0].number, 1);
        EXPECT_EQ(slice.lines[0].text, "hello world");
    }

    TEST(ConsoleHistoryTest, AssemblesEchoStyleArgumentsIntoOneLine)
    {
        Ipc::ConsoleHistory history{};
        history.append_chunk("one ");
        history.append_chunk("two ");
        history.append_chunk("three");
        history.append_chunk("\n");

        const auto slice = history.read(std::nullopt, 10);
        ASSERT_EQ(slice.lines.size(), 1);
        EXPECT_EQ(slice.lines[0].text, "one two three");
    }

    TEST(ConsoleHistoryTest, CarriageReturnIsATerminatorAndSwallowsLineFeed)
    {
        Ipc::ConsoleHistory history{};
        history.append_chunk("loading 34%\rloading 78%\r\n");
        history.append_chunk("done\n");

        const auto slice = history.read(std::nullopt, 10);
        ASSERT_EQ(slice.lines.size(), 3);
        EXPECT_EQ(slice.lines[0].text, "loading 34%");
        EXPECT_EQ(slice.lines[1].text, "loading 78%");
        EXPECT_EQ(slice.lines[2].text, "done");
    }

    TEST(ConsoleHistoryTest, CarriageReturnKeepsTrailingEmptyLine)
    {
        Ipc::ConsoleHistory history{};
        history.append_chunk("text\r\n");
        history.append_chunk("\r\n");

        const auto slice = history.read(std::nullopt, 10);
        ASSERT_EQ(slice.lines.size(), 2);
        EXPECT_EQ(slice.lines[0].text, "text");
        EXPECT_EQ(slice.lines[1].text, "");
    }

    TEST(ConsoleHistoryTest, StripsControlCharacters)
    {
        Ipc::ConsoleHistory history{};
        history.append_chunk("\x08\x1B[31mte\x7Fst\tok\n");

        const auto slice = history.read(std::nullopt, 10);
        ASSERT_EQ(slice.lines.size(), 1);
        EXPECT_EQ(slice.lines[0].text, "[31mtest\tok");
    }

    TEST(ConsoleHistoryTest, RepairsInvalidUtf8Bytes)
    {
        Ipc::ConsoleHistory history{};
        history.append_chunk(
          std::string{"ok\xFF"
                      "bad\n"});

        const auto slice = history.read(std::nullopt, 10);
        ASSERT_EQ(slice.lines.size(), 1);
        EXPECT_EQ(
          slice.lines[0].text, std::string{"ok\xEF\xBF\xBD"
                                           "bad"});
    }

    TEST(ConsoleHistoryTest, JoinsSplitUtf8SequenceAcrossChunks)
    {
        Ipc::ConsoleHistory history{};
        history.append_chunk(std::string{"ru\xD0"});
        history.append_chunk(std::string{"\xB5st\n"});

        const auto slice = history.read(std::nullopt, 10);
        ASSERT_EQ(slice.lines.size(), 1);
        EXPECT_EQ(
          slice.lines[0].text, std::string{"ru\xD0\xB5"
                                           "st"});
    }

    TEST(ConsoleHistoryTest, TruncatesAbnormallyLongLine)
    {
        Ipc::ConsoleHistory history{};
        history.append_chunk(std::string(Ipc::ConsoleHistory::max_line_length + 128, 'a'));
        history.append_chunk("\n");

        const auto slice = history.read(std::nullopt, 10);
        ASSERT_EQ(slice.lines.size(), 2);
        EXPECT_EQ(slice.lines[0].text.size(), Ipc::ConsoleHistory::max_line_length + sizeof(" [truncated]") - 1);
        EXPECT_EQ(slice.lines[0].text.back(), ']');
        EXPECT_EQ(slice.lines[1].text.size(), std::size_t{128} - 1);
        EXPECT_EQ(slice.lines[1].text.front(), 'a');
    }

    TEST(ConsoleHistoryTest, EvictsOldestLinesOnOverflow)
    {
        Ipc::ConsoleHistory history{};
        for (int index = 0; index < 5000; ++index) {
            history.append_chunk(std::to_string(index) + "\n");
        }

        const auto slice = history.read(std::nullopt, Ipc::ConsoleHistory::max_lines + 10);
        ASSERT_EQ(slice.lines.size(), Ipc::ConsoleHistory::max_lines);
        EXPECT_EQ(slice.oldest_line, 905);
        EXPECT_EQ(slice.last_line, 5000);
        EXPECT_EQ(slice.lines.front().text, "904");
        EXPECT_EQ(slice.lines.back().text, "4999");
    }

    TEST(ConsoleHistoryTest, ReadWithOffsetStartsAtRequestedNumber)
    {
        Ipc::ConsoleHistory history{};
        for (int index = 0; index < 10; ++index) {
            history.append_chunk("line\n");
        }

        const auto slice = history.read(std::uint64_t{8}, 50);
        ASSERT_EQ(slice.lines.size(), 3);
        EXPECT_EQ(slice.lines[0].number, 8);
        EXPECT_EQ(slice.lines.back().number, 10);
    }

    TEST(ConsoleHistoryTest, ReadWithOffsetBeforeOldestStartsAtOldest)
    {
        Ipc::ConsoleHistory history{};
        for (int index = 0; index < 10; ++index) {
            history.append_chunk("line\n");
        }

        const auto slice = history.read(std::uint64_t{1}, 50);
        ASSERT_EQ(slice.lines.size(), 10);
        EXPECT_EQ(slice.lines.front().number, 1);
    }

    TEST(ConsoleHistoryTest, ReadWithoutOffsetReturnsLastLines)
    {
        Ipc::ConsoleHistory history{};
        for (int index = 0; index < 10; ++index) {
            history.append_chunk(std::to_string(index) + "\n");
        }

        const auto slice = history.read(std::nullopt, 3);
        ASSERT_EQ(slice.lines.size(), 3);
        EXPECT_EQ(slice.lines[0].text, "7");
        EXPECT_EQ(slice.lines[2].text, "9");
    }

    TEST(ConsoleHistoryTest, ReadBetweenReturnsTheRequestedRange)
    {
        Ipc::ConsoleHistory history{};
        history.append_chunk("first\n");
        const auto before = history.last_number();
        ASSERT_EQ(before, 1);

        history.append_chunk("second\n");
        history.append_chunk("third\n");
        const auto after = history.last_number();
        history.append_chunk("fourth\n");

        const auto lines = history.read_between(before, after);
        ASSERT_EQ(lines.size(), 2);
        EXPECT_EQ(lines[0].text, "second");
        EXPECT_EQ(lines[1].text, "third");

        EXPECT_TRUE(history.read_between(after, after).empty());
        EXPECT_TRUE(history.read_between(after, before).empty());
    }

    TEST(ConsoleHistoryTest, ReadBetweenSkipsEvictedLines)
    {
        Ipc::ConsoleHistory history{};
        for (int index = 0; index < 5000; ++index) {
            history.append_chunk(std::to_string(index) + "\n");
        }

        const auto lines = history.read_between(0, 1000);
        ASSERT_EQ(lines.size(), 96);
        EXPECT_EQ(lines.front().number, 905);
        EXPECT_EQ(lines.back().number, 1000);
    }

    TEST(ConsoleHistoryTest, ReplacesIllFormedUtf8Sequences)
    {
        Ipc::ConsoleHistory history{};
        // A surrogate and an overlong form: both look like valid sequences at first glance
        history.append_chunk(
          std::string{"a\xED\xA0\x80"
                      "b\xE0\x80\x80"
                      "c\n"});

        const auto slice = history.read(std::nullopt, 10);
        ASSERT_EQ(slice.lines.size(), 1);

        const std::string replaced{"\xEF\xBF\xBD\xEF\xBF\xBD\xEF\xBF\xBD"};
        EXPECT_EQ(slice.lines[0].text, "a" + replaced + "b" + replaced + "c");
    }

    TEST(ConsoleHistoryTest, TruncatesLongLineAtCharacterBoundary)
    {
        Ipc::ConsoleHistory history{};
        std::string text{"a"};
        while (text.size() <= Ipc::ConsoleHistory::max_line_length) {
            text += "\xD0\xB6";
        }

        history.append_chunk(text + "\n");

        const auto slice = history.read(std::nullopt, 10);
        ASSERT_FALSE(slice.lines.empty());

        const auto& line = slice.lines[0].text;
        const auto body = line.substr(0, line.size() - (sizeof(" [truncated]") - 1));
        ASSERT_EQ(body.size() % 2, 1);
        EXPECT_EQ(body.substr(body.size() - 2), "\xD0\xB6");
    }

    TEST(ConsoleHistoryTest, EmptyHistoryHasZeroNumbers)
    {
        Ipc::ConsoleHistory history{};

        EXPECT_EQ(history.last_number(), 0);

        const auto slice = history.read(std::nullopt, 10);
        EXPECT_TRUE(slice.lines.empty());
        EXPECT_EQ(slice.oldest_line, 0);
        EXPECT_EQ(slice.last_line, 0);
    }

    TEST(ConsoleHistoryTest, ConcurrentAppendKeepsEveryLine)
    {
        Ipc::ConsoleHistory history{};
        constexpr auto threads = 4;
        constexpr auto chunks_per_thread = 500;

        {
            std::vector<std::thread> workers{};
            for (auto index = 0; index < threads; ++index) {
                workers.emplace_back([&history] {
                    for (auto chunk = 0; chunk < chunks_per_thread; ++chunk) {
                        history.append_chunk("x\n");
                    }
                });
            }

            for (auto& worker : workers) {
                worker.join();
            }
        }

        EXPECT_EQ(history.read_between(0, history.last_number()).size(), threads * chunks_per_thread);
    }
}
