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
#include <algorithm>
#include <charconv>
#include <random>
#include <utility>

namespace {
    /// The longest uninterrupted wait, so a stop request is noticed quickly.
    constexpr auto max_wait_slice = std::chrono::milliseconds{100};

    constexpr std::string_view begin_suffix = "b";
    constexpr std::string_view end_suffix = "e";

    /// Generates the per-process marker prefix.
    std::string make_prefix()
    {
        std::random_device device{};
        const auto nonce = (static_cast<std::uint64_t>(device()) << 32U) | device();

        return "__rehlds_ipc_" + std::to_string(nonce) + "_";
    }
}

namespace Ipc {
    CommandTracker::CommandTracker(std::shared_ptr<const ConsoleHistory> history) :
      history_(std::move(history)),
      prefix_(make_prefix())
    {
    }

    std::string CommandTracker::marker(const std::uint64_t id, const bool end) const
    {
        return prefix_ + std::to_string(id) + std::string{end ? end_suffix : begin_suffix};
    }

    ExecResult CommandTracker::execute(
      const EnqueueFunction& enqueue, const std::string& command, const std::chrono::milliseconds wait,
      const StopPredicate& should_stop)
    {
        std::uint64_t id{};
        {
            const auto lock = std::lock_guard{mutex_};
            id = next_id_++;
            executions_.emplace(id, Execution{});
        }

        // The newline before the end marker also terminates an unbalanced quote or a comment in the command
        enqueue("echo " + marker(id, false) + "\n" + command + "\necho " + marker(id, true));

        Execution execution{};
        {
            auto lock = std::unique_lock{mutex_};
            const auto deadline = std::chrono::steady_clock::now() + wait;

            while (!executions_[id].finished) {
                const auto now = std::chrono::steady_clock::now();
                if ((now >= deadline) || (should_stop && should_stop())) {
                    break;
                }

                const auto slice = std::min<std::chrono::steady_clock::duration>(deadline - now, max_wait_slice);
                finished_signal_.wait_for(lock, slice);
            }

            execution = executions_[id];
            executions_.erase(id);
        }

        ExecResult result{};
        result.complete = execution.finished;
        result.last_line = history_->last_number();

        if (execution.started) {
            const auto last_line = execution.finished ? execution.last_line : result.last_line;

            for (auto& line : history_->read_between(execution.first_line, last_line)) {
                result.lines.push_back(std::move(line.text));
            }
        }

        return result;
    }

    bool CommandTracker::filter_output(const std::string_view text)
    {
        if (text == "\n") {
            return hide_next_newline_.exchange(false);
        }

        // Cheap rejection of the regular console traffic, without locking
        if (text.find(prefix_) == std::string_view::npos) {
            hide_next_newline_ = false;
            return false;
        }

        const auto lock = std::lock_guard{mutex_};

        // The echo command prints every argument followed by a space, then a separate newline
        auto token = text;
        if (!token.empty() && (token.back() == '\n')) {
            token.remove_suffix(1);
        }

        if (token.empty() || (token.back() != ' ') || (token.substr(0, prefix_.size()) != prefix_)) {
            hide_next_newline_ = false;
            return false;
        }

        token.remove_prefix(prefix_.size());
        token.remove_suffix(1);

        if (token.empty()) {
            return false;
        }

        const auto end = (token.back() == end_suffix.front());
        if (!end && (token.back() != begin_suffix.front())) {
            return false;
        }

        token.remove_suffix(1);

        std::uint64_t id{};
        const auto [rest, error] = std::from_chars(token.data(), token.data() + token.size(), id);
        if ((error != std::errc{}) || (rest != (token.data() + token.size()))) {
            return false;
        }

        hide_next_newline_ = (text.back() != '\n');

        // A marker of an abandoned execution is still hidden
        if (const auto execution = executions_.find(id); execution != executions_.end()) {
            if (end) {
                execution->second.last_line = history_->last_number();
                execution->second.finished = true;
                finished_signal_.notify_all();
            }
            else {
                execution->second.first_line = history_->last_number();
                execution->second.started = true;
            }
        }

        return true;
    }
}
