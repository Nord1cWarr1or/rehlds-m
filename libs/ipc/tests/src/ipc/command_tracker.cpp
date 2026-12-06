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

#include "ipc/command_tracker.hpp"
#include <gtest/gtest.h>
#include <chrono>
#include <map>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace {
    using namespace std::chrono_literals;

    /**
     * @brief Simulates the engine and the launcher output path around the tracker.
     *
     * Executes queued console text line by line: \c echo prints its arguments the way the
     * engine does (each followed by a space, then a separate newline), any other command prints
     * the output registered for it. Every chunk passes the tracker filter before the history.
     */
    class FakeEngine final {
      public:
        FakeEngine() : tracker(history)
        {
        }

        void print(const std::string& text)
        {
            printed.push_back(text);

            if (!tracker.filter_output(text)) {
                history->append_chunk(text);
            }
        }

        void execute(const std::string& text)
        {
            std::istringstream stream{text};
            std::string line{};

            while (std::getline(stream, line)) {
                if (line.rfind("echo ", 0) == 0) {
                    std::istringstream arguments{line.substr(5)};
                    std::string argument{};
                    while (arguments >> argument) {
                        print(argument + " ");
                    }

                    print("\n");
                }
                else if (const auto output = outputs.find(line); output != outputs.end()) {
                    print(output->second);
                }
            }
        }

        std::shared_ptr<Ipc::ConsoleHistory> history{std::make_shared<Ipc::ConsoleHistory>()};
        Ipc::CommandTracker tracker;
        std::map<std::string, std::string> outputs{};
        std::vector<std::string> printed{};
    };

    TEST(CommandTrackerTest, CollectsExactlyTheCommandOutput)
    {
        FakeEngine engine{};
        engine.outputs["status"] = "hostname: test\nmap: de_dust2\n";
        engine.print("before\n");

        const auto enqueue = [&engine](const std::string& text) {
            engine.print("noise while queued\n");
            engine.execute(text);
            engine.print("noise after\n");
        };

        const auto result = engine.tracker.execute(enqueue, "status", 1s);

        EXPECT_TRUE(result.complete);
        ASSERT_EQ(result.lines.size(), 2);
        EXPECT_EQ(result.lines[0], "hostname: test");
        EXPECT_EQ(result.lines[1], "map: de_dust2");
        EXPECT_EQ(result.last_line, engine.history->last_number());
    }

    TEST(CommandTrackerTest, HidesMarkersFromTheHistory)
    {
        FakeEngine engine{};
        const auto enqueue = [&engine](const std::string& text) {
            engine.execute(text);
        };

        const auto result = engine.tracker.execute(enqueue, "echo hello world", 1s);

        ASSERT_EQ(result.lines.size(), 1);
        EXPECT_EQ(result.lines[0], "hello world ");

        const auto slice = engine.history->read(std::nullopt, 100);
        ASSERT_EQ(slice.lines.size(), 1);
        EXPECT_EQ(slice.lines[0].text, "hello world ");
    }

    TEST(CommandTrackerTest, CompletesWithoutOutput)
    {
        FakeEngine engine{};
        const auto enqueue = [&engine](const std::string& text) {
            engine.execute(text);
        };

        const auto result = engine.tracker.execute(enqueue, "sv_gravity 800", 1s);

        EXPECT_TRUE(result.complete);
        EXPECT_TRUE(result.lines.empty());
        EXPECT_EQ(engine.history->last_number(), 0);
    }

    TEST(CommandTrackerTest, WaitsForTheServerThread)
    {
        FakeEngine engine{};
        std::thread server{};

        const auto enqueue = [&](const std::string& text) {
            server = std::thread([&engine, text] {
                std::this_thread::sleep_for(30ms);
                engine.execute(text);
            });
        };

        const auto result = engine.tracker.execute(enqueue, "echo done", 5s);
        server.join();

        EXPECT_TRUE(result.complete);
        ASSERT_EQ(result.lines.size(), 1);
        EXPECT_EQ(result.lines[0], "done ");
    }

    TEST(CommandTrackerTest, ReturnsPartialOutputWhenTheCommandDoesNotFinish)
    {
        FakeEngine engine{};
        std::string queued{};

        const auto enqueue = [&](const std::string& text) {
            queued = text;
            // Only the begin marker and the start of the command output make it in time
            engine.execute(text.substr(0, text.find('\n') + 1));
            engine.print("loading\n");
        };

        const auto started = std::chrono::steady_clock::now();
        const auto result = engine.tracker.execute(enqueue, "changelevel de_dust2", 50ms);

        EXPECT_GE(std::chrono::steady_clock::now() - started, 50ms);
        EXPECT_FALSE(result.complete);
        ASSERT_EQ(result.lines.size(), 1);
        EXPECT_EQ(result.lines[0], "loading");

        // The end marker of the abandoned execution arrives later and is still hidden
        engine.execute(queued.substr(queued.rfind('\n') + 1));
        EXPECT_EQ(engine.history->last_number(), 1);
    }

    TEST(CommandTrackerTest, ZeroWaitReturnsAtOnce)
    {
        FakeEngine engine{};
        bool enqueued{};

        const auto result = engine.tracker.execute(
          [&enqueued](const std::string&) {
              enqueued = true;
          },
          "status", 0ms);

        EXPECT_TRUE(enqueued);
        EXPECT_FALSE(result.complete);
        EXPECT_TRUE(result.lines.empty());
    }

    TEST(CommandTrackerTest, StopPredicateAbortsTheWait)
    {
        FakeEngine engine{};
        const auto started = std::chrono::steady_clock::now();
        const auto result = engine.tracker.execute(
          [](const std::string&) {}, "status", 10s,
          [] {
              return true;
          });

        EXPECT_LT(std::chrono::steady_clock::now() - started, 1s);
        EXPECT_FALSE(result.complete);
    }

    TEST(CommandTrackerTest, ConsoleTextCannotForgeAMarker)
    {
        FakeEngine engine{};
        engine.print("__rehlds_ipc_1_1e \n");
        engine.print("\n");

        EXPECT_EQ(engine.history->last_number(), 2);
    }

    TEST(CommandTrackerTest, OnlyTheNewlineRightAfterAMarkerIsHidden)
    {
        FakeEngine engine{};
        const auto enqueue = [&engine](const std::string& text) {
            engine.execute(text);
            engine.print("\n");
        };

        static_cast<void>(engine.tracker.execute(enqueue, "sv_gravity 800", 1s));

        const auto slice = engine.history->read(std::nullopt, 10);
        ASSERT_EQ(slice.lines.size(), 1);
        EXPECT_EQ(slice.lines[0].text, "");
    }

    TEST(CommandTrackerTest, ConcurrentExecutionsGetTheirOwnOutput)
    {
        FakeEngine engine{};
        std::mutex engine_mutex{};
        std::vector<std::thread> clients{};
        std::vector<Ipc::ExecResult> results(8);

        for (std::size_t index = 0; index < results.size(); ++index) {
            clients.emplace_back([&, index] {
                const auto enqueue = [&](const std::string& text) {
                    const auto lock = std::lock_guard{engine_mutex};
                    engine.execute(text);
                };

                results[index] = engine.tracker.execute(enqueue, "echo client" + std::to_string(index), 5s);
            });
        }

        for (auto& client : clients) {
            client.join();
        }

        for (std::size_t index = 0; index < results.size(); ++index) {
            ASSERT_EQ(results[index].lines.size(), 1);
            EXPECT_EQ(results[index].lines[0], "client" + std::to_string(index) + " ");
        }
    }
}
