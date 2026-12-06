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

#pragma once

#include "util/circular_buffer.hpp"
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace Ipc {
    /**
     * @brief A single console line with its globally unique number.
     */
    struct Line {
        /// The globally unique, monotonically increasing line number.
        std::uint64_t number{};

        /// The sanitized line text without the trailing newline.
        std::string text{};
    };

    /**
     * @brief A slice of the console history returned by a read operation.
     */
    struct HistorySlice {
        /// The requested lines, ordered from oldest to newest.
        std::vector<Line> lines{};

        /// The number of the oldest retained line, or 0 when the history is empty.
        std::uint64_t oldest_line{};

        /// The number of the newest retained line, or 0 when the history is empty.
        std::uint64_t last_line{};
    };

    /**
     * @brief Thread-safe ring buffer of the most recent console lines.
     *
     * Assembles fragmented engine output into complete lines (the engine may
     * print a single line in several chunks without a trailing newline),
     * strips control characters, replaces ill-formed UTF-8 sequences and truncates
     * abnormally long lines. Every line gets a globally unique, monotonically
     * increasing number that survives buffer eviction, so a reader can poll
     * for lines newer than a remembered number without gaps or duplicates.
     */
    class ConsoleHistory final {
      public:
        /// The maximum number of lines kept in the history.
        static constexpr std::size_t max_lines = 4096;

        /// The maximum length of a single line before it gets truncated.
        static constexpr std::size_t max_line_length = 8192;

        /**
         * @brief Appends raw engine output to the history.
         *
         * The chunk is buffered and split into complete lines; an incomplete
         * trailing line is held until the rest of it arrives.
         *
         * @param chunk The raw output chunk.
         */
        void append_chunk(std::string_view chunk);

        /**
         * @brief Reads lines from the history.
         *
         * @param offset When provided, reading starts at the first retained
         * line with a number greater than or equal to it; otherwise the last
         * \c limit lines are returned.
         * @param limit The maximum number of lines to return.
         *
         * @return The requested slice of the history.
         */
        [[nodiscard]] HistorySlice read(const std::optional<std::uint64_t>& offset, std::size_t limit) const;

        /**
         * @brief Reads the retained lines in a number range.
         *
         * @param after The line number to read after (exclusive).
         * @param up_to The last line number to read (inclusive).
         *
         * @return The lines numbered (after, up_to], ordered from oldest to newest.
         */
        [[nodiscard]] std::vector<Line> read_between(std::uint64_t after, std::uint64_t up_to) const;

        /**
         * @brief Returns the number of the newest retained line.
         *
         * @return The newest line number, or 0 when the history is empty.
         */
        [[nodiscard]] std::uint64_t last_number() const noexcept;

      private:
        /// Sanitizes and stores the pending line, then clears the pending buffer.
        void flush_line();

        /// The mutex guarding the history state.
        mutable std::mutex mutex_{};

        /// The ring buffer of retained lines, ordered from oldest to newest.
        Util::CircularBuffer<Line, max_lines> lines_{};

        /// The number assigned to the next line.
        std::uint64_t next_number_{1};

        /// The output fragment waiting for the rest of its line.
        std::string pending_{};

        /// A flag indicating that a line feed right after a carriage return must be skipped.
        bool drop_next_line_feed_{};
    };
}
