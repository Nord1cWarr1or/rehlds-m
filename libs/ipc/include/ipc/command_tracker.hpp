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

#pragma once

#include "ipc/console_history.hpp"
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

namespace Ipc {
    /**
     * @brief The outcome of a console command execution.
     */
    struct ExecResult {
        /// The console lines printed by the command.
        std::vector<std::string> lines{};

        /// The number of the newest history line when the result was built.
        std::uint64_t last_line{};

        /// Whether the command finished executing within the wait window.
        bool complete{};
    };

    /**
     * @brief Executes console commands and collects exactly the output each of them printed.
     *
     * The engine executes console text in a later frame, which the launcher cannot observe. The
     * tracker therefore surrounds the command with two \c echo commands printing unique markers:
     * the history lines between the markers are exactly the command output, regardless of other
     * console traffic and of how many frames the engine skips or spends on the command. The
     * markers are consumed by \c filter_output and never reach the console or the log.
     */
    class CommandTracker final {
      public:
        /// Hands console text to the server thread (e.g. \c Model::ServerLoop::enqueue_input).
        using EnqueueFunction = std::function<void(std::string text)>;

        /// A predicate telling the tracker to stop waiting early (e.g. on shutdown).
        using StopPredicate = std::function<bool()>;

        /**
         * @brief Constructs the tracker.
         *
         * @param history The console history fed by the engine output that passed \c filter_output.
         */
        explicit CommandTracker(std::shared_ptr<const ConsoleHistory> history);

        /**
         * @brief Executes a console command and waits for its output.
         *
         * When the command does not finish within the wait window (e.g. the server is changing
         * the map), the result is marked incomplete and holds the lines printed so far. Output
         * printed later (timers, map loading) can be read from the history.
         *
         * @param enqueue The function handing the console text to the server thread.
         * @param command The console command without newlines.
         * @param wait The maximum time to wait for the execution; zero returns at once.
         * @param should_stop The optional predicate aborting the wait early.
         *
         * @return The execution result.
         */
        [[nodiscard]] ExecResult execute(
          const EnqueueFunction& enqueue, const std::string& command, std::chrono::milliseconds wait,
          const StopPredicate& should_stop = {});

        /**
         * @brief Consumes the marker output of tracked commands.
         *
         * Must see every chunk of the engine console output before it is logged.
         *
         * @param text The output chunk.
         *
         * @return \c true if the chunk belongs to a marker and must be hidden.
         */
        [[nodiscard]] bool filter_output(std::string_view text);

      private:
        /// The progress of a tracked command.
        struct Execution {
            bool started{};
            bool finished{};
            std::uint64_t first_line{};
            std::uint64_t last_line{};
        };

        /// Builds the marker text printed by the engine (the echo command appends a space).
        [[nodiscard]] std::string marker(std::uint64_t id, bool end) const;

        /// The console history.
        std::shared_ptr<const ConsoleHistory> history_;

        /// The marker prefix, unique for the process so console text cannot forge a marker.
        std::string prefix_{};

        /// The mutex guarding the tracker state.
        std::mutex mutex_{};

        /// Signals finished executions.
        std::condition_variable finished_signal_{};

        /// The executions waited for, by marker identifier.
        std::map<std::uint64_t, Execution> executions_{};

        /// The identifier of the next execution.
        std::uint64_t next_id_{1};

        /// The newline printed by echo right after a marker must be hidden as well.
        std::atomic<bool> hide_next_newline_{false};
    };
}
