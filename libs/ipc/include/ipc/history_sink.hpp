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

#include "ipc/console_history.hpp"
#include "util/string.hpp"
#include <spdlog/sinks/base_sink.h>
#include <memory>
#include <mutex>
#include <string_view>
#include <unordered_map>

namespace Ipc {
    /**
     * @brief Formats log messages exactly like the console view does.
     *
     * Console text (info level) is passed through as-is, internal launcher
     * messages get their level prefix and a trailing newline.
     */
    class ConsoleFormatter final : public spdlog::formatter {
      public:
        /**
         * @brief Formats a log message into the output buffer.
         *
         * @param msg The log message.
         * @param dest The output buffer.
         */
        void format(const spdlog::details::log_msg& msg, spdlog::memory_buf_t& dest) override
        {
            static const std::unordered_map<spdlog::level::level_enum, const char*> prefixes = {
              {spdlog::level::debug,    "DEBUG"      },
              {spdlog::level::warn,     "WARNING"    },
              {spdlog::level::err,      "ERROR"      },
              {spdlog::level::critical, "FATAL ERROR"}
            };

            const auto prefix = prefixes.find(msg.level);
            const auto formatted = Util::str::format(
              "{}{}", (prefix == prefixes.end()) ? "" : Util::str::format("[{}] ", prefix->second), msg.payload);
            dest.append(formatted.data(), formatted.data() + formatted.size());

            if (spdlog::level::info != msg.level) {
                constexpr auto* newline = "\n";
                dest.append(newline, newline + 1);
            }
        }

        /**
         * @brief Clones the formatter.
         *
         * @return A copy of the formatter.
         */
        [[nodiscard]] std::unique_ptr<spdlog::formatter> clone() const override
        {
            return std::make_unique<ConsoleFormatter>();
        }
    };

    /**
     * @brief spdlog sink feeding console output into the console history.
     *
     * @tparam Mutex The sink synchronization primitive.
     */
    template <typename Mutex>
    class HistorySink final : public spdlog::sinks::base_sink<Mutex> {
      public:
        /**
         * @brief Constructs the sink.
         *
         * @param history The console history to append formatted output to.
         */
        explicit HistorySink(std::shared_ptr<ConsoleHistory> history) : history_(std::move(history))
        {
            spdlog::sinks::base_sink<Mutex>::set_formatter(std::make_unique<ConsoleFormatter>());
        }

      protected:
        /**
         * @brief Processes a log message.
         *
         * @param msg The log message.
         */
        void sink_it_(const spdlog::details::log_msg& msg) override
        {
            spdlog::memory_buf_t formatted;
            spdlog::sinks::base_sink<Mutex>::formatter_->format(msg, formatted);
            history_->append_chunk(std::string_view{formatted.data(), formatted.size()});
        }

        /**
         * @brief Flushes the sink. The history keeps data in memory only.
         */
        void flush_() override
        {
        }

      private:
        /// The console history fed by this sink.
        std::shared_ptr<ConsoleHistory> history_;
    };

    /// The HistorySink variant used by the console bridge.
    using HistorySinkMt = HistorySink<std::mutex>;
}
