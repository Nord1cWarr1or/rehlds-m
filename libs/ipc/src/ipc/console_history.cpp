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
#include "util/utf8.hpp"
#include <algorithm>

namespace Ipc {
    void ConsoleHistory::append_chunk(const std::string_view chunk)
    {
        const auto lock = std::lock_guard{mutex_};

        for (const char byte : chunk) {
            if (byte == '\r') {
                flush_line();
                drop_next_line_feed_ = true;
                continue;
            }

            if (byte == '\n') {
                if (drop_next_line_feed_) {
                    drop_next_line_feed_ = false;
                    continue;
                }

                flush_line();
                continue;
            }

            drop_next_line_feed_ = false;

            const auto unsigned_byte = static_cast<unsigned char>(byte);
            if (((unsigned_byte < 0x20) && (byte != '\t')) || (unsigned_byte == 0x7F)) {
                continue;
            }

            pending_.push_back(byte);

            if (pending_.size() > max_line_length) {
                flush_line();
            }
        }
    }

    HistorySlice ConsoleHistory::read(const std::optional<std::uint64_t>& offset, const std::size_t limit) const
    {
        const auto lock = std::lock_guard{mutex_};

        HistorySlice slice{};
        if (lines_.empty()) {
            return slice;
        }

        slice.oldest_line = lines_.front().number;
        slice.last_line = lines_.back().number;

        std::size_t start = 0;
        if (offset.has_value()) {
            const auto first_number = lines_.front().number;
            start = static_cast<std::size_t>(std::max(*offset, first_number) - first_number);
        }
        else if (lines_.size() > limit) {
            start = lines_.size() - limit;
        }

        for (auto index = start; (index < lines_.size()) && (slice.lines.size() < limit); ++index) {
            slice.lines.push_back(lines_[index]);
        }

        return slice;
    }

    std::vector<Line> ConsoleHistory::read_between(const std::uint64_t after, const std::uint64_t up_to) const
    {
        const auto lock = std::lock_guard{mutex_};

        std::vector<Line> result{};
        if (lines_.empty() || (up_to <= after)) {
            return result;
        }

        const auto first_number = lines_.front().number;
        const auto start = static_cast<std::size_t>(std::max(after + 1, first_number) - first_number);

        for (auto index = start; (index < lines_.size()) && (lines_[index].number <= up_to); ++index) {
            result.push_back(lines_[index]);
        }

        return result;
    }

    std::uint64_t ConsoleHistory::last_number() const noexcept
    {
        const auto lock = std::lock_guard{mutex_};

        return lines_.empty() ? 0 : lines_.back().number;
    }

    void ConsoleHistory::flush_line()
    {
        auto line = Util::utf8::sanitize(pending_);
        pending_.clear();

        if (line.size() > max_line_length) {
            // Cut at a character boundary, so the line stays well-formed UTF-8
            auto length = max_line_length;
            while ((length > 0) && Util::utf8::is_continuation(static_cast<unsigned char>(line[length]))) {
                --length;
            }

            line.resize(length);
            line += " [truncated]";
        }

        lines_.emplace_back(Line{next_number_++, std::move(line)});
    }
}
