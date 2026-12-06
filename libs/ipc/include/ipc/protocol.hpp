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
#include <nlohmann/json.hpp>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace Model {
    struct ServerStatus;
}

namespace Ipc {
    /// The console operation requested by a client.
    enum class Op { exec, read, status, ping };

    /// The default maximum time to wait for a command execution in milliseconds.
    constexpr int default_wait_ms = 1000;

    /// The upper limit of the command execution wait time in milliseconds.
    constexpr int max_wait_ms = 10000;

    /// The maximum console command length in bytes.
    constexpr std::size_t max_command_length = 4096;

    /// The default number of lines returned by a read request.
    constexpr std::size_t default_read_limit = 50;

    /// The maximum number of lines returned by a read request.
    constexpr std::size_t max_read_limit = 1000;

    /**
     * @brief A parsed client request.
     *
     * When \c valid is \c false, the request must be answered with a
     * \c bad_request error carrying \c error_detail.
     */
    struct Request {
        /// The client request identifier, echoed in the reply (0 when missing).
        std::int64_t id{};

        /// The requested operation.
        Op op{};

        /// The console command for \c exec requests.
        std::string cmd{};

        /// The maximum time to wait for the command execution in milliseconds for \c exec requests.
        int wait_ms{default_wait_ms};

        /// The start line number for \c read requests, when provided.
        std::optional<std::uint64_t> offset{};

        /// The maximum number of lines for \c read requests.
        std::size_t limit{default_read_limit};

        /// The reason the request was rejected.
        std::string error_detail{};

        /// Whether the request passed validation.
        bool valid{};
    };

    /**
     * @brief Parses a single JSON-lines request.
     *
     * Never throws: malformed input yields an invalid request with an error
     * detail instead.
     *
     * @param line The raw request line without the trailing newline.
     *
     * @return The parsed request.
     */
    [[nodiscard]] Request parse_request(std::string_view line);

    /**
     * @brief Builds the reply for a successful request without payload.
     *
     * @param id The client request identifier.
     *
     * @return The reply as a JSON value.
     */
    [[nodiscard]] nlohmann::json build_ok_reply(std::int64_t id);

    /**
     * @brief Builds the reply for an executed command.
     *
     * @param id The client request identifier.
     * @param lines The console lines printed by the command.
     * @param last_line The number of the newest history line.
     * @param complete Whether the command finished executing within the wait window.
     *
     * @return The reply as a JSON value.
     */
    [[nodiscard]] nlohmann::json
      build_exec_reply(std::int64_t id, const std::vector<std::string>& lines, std::uint64_t last_line, bool complete);

    /**
     * @brief Builds the reply for a history read.
     *
     * @param id The client request identifier.
     * @param lines The read lines with their numbers.
     * @param oldest_line The number of the oldest retained history line.
     * @param last_line The number of the newest retained history line.
     *
     * @return The reply as a JSON value.
     */
    [[nodiscard]] nlohmann::json build_read_reply(
      std::int64_t id, const std::vector<Line>& lines, std::uint64_t oldest_line, std::uint64_t last_line);

    /**
     * @brief Builds the reply for a status request.
     *
     * @param id The client request identifier.
     * @param status The server status.
     *
     * @return The reply as a JSON value.
     */
    [[nodiscard]] nlohmann::json build_status_reply(std::int64_t id, const Model::ServerStatus& status);

    /**
     * @brief Builds an error reply.
     *
     * @param id The client request identifier.
     * @param error The machine-readable error code.
     * @param detail The optional human-readable explanation.
     *
     * @return The reply as a JSON value.
     */
    [[nodiscard]] nlohmann::json build_error_reply(std::int64_t id, std::string_view error, std::string_view detail);
}
