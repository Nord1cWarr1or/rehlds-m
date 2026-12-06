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

#include "ipc/protocol.hpp"
#include "model/server_status.hpp"
#include <algorithm>

namespace {
    using Json = nlohmann::json;

    constexpr auto* op_exec = "exec";
    constexpr auto* op_read = "read";
    constexpr auto* op_status = "status";
    constexpr auto* op_ping = "ping";

    constexpr auto* error_bad_request = "bad_request";

    /**
     * @brief Safely reads an integer field from a JSON object.
     *
     * @param request The JSON object.
     * @param key The field name.
     *
     * @return The value, or \c std::nullopt when the field is missing or has
     * another type.
     */
    std::optional<std::int64_t> get_integer(const Json& request, const std::string& key)
    {
        const auto field = request.find(key);
        if ((field == request.end()) || !field->is_number_integer()) {
            return std::nullopt;
        }

        return field->get<std::int64_t>();
    }

    /**
     * @brief Safely reads an unsigned integer field from a JSON object.
     *
     * @param request The JSON object.
     * @param key The field name.
     *
     * @return The value, or \c std::nullopt when the field is missing or has
     * another type.
     */
    std::optional<std::uint64_t> get_unsigned(const Json& request, const std::string& key)
    {
        const auto field = request.find(key);
        if ((field == request.end()) || !field->is_number_unsigned()) {
            return std::nullopt;
        }

        return field->get<std::uint64_t>();
    }

    /**
     * @brief Safely reads a string field from a JSON object.
     *
     * @param request The JSON object.
     * @param key The field name.
     *
     * @return The value, or \c std::nullopt when the field is missing or has
     * another type.
     */
    std::optional<std::string> get_string(const Json& request, const std::string& key)
    {
        const auto field = request.find(key);
        if ((field == request.end()) || !field->is_string()) {
            return std::nullopt;
        }

        return field->get<std::string>();
    }
}

namespace Ipc {
    Request parse_request(const std::string_view line)
    {
        Request request{};

        const auto parsed = Json::parse(line, nullptr, false);
        if (parsed.is_discarded()) {
            request.error_detail = "invalid json";
            return request;
        }

        if (!parsed.is_object()) {
            request.error_detail = "not an object";
            return request;
        }

        if (const auto id = get_integer(parsed, "id"); id.has_value()) {
            request.id = *id;
        }

        const auto op = get_string(parsed, "op");
        if (!op.has_value()) {
            request.error_detail = "missing op";
            return request;
        }

        if (op_ping == *op) {
            request.op = Op::ping;
            request.valid = true;
        }
        else if (op_status == *op) {
            request.op = Op::status;
            request.valid = true;
        }
        else if (op_exec == *op) {
            request.op = Op::exec;

            const auto cmd = get_string(parsed, "cmd");
            if (!cmd.has_value() || cmd->empty()) {
                request.error_detail = "missing or empty cmd";
            }
            else if (cmd->size() > max_command_length) {
                request.error_detail = "cmd is too long";
            }
            else if (std::string::npos != cmd->find('\n')) {
                request.error_detail = "newline in cmd";
            }
            else {
                request.cmd = *cmd;

                const auto wait_ms = get_integer(parsed, "wait_ms");
                request.wait_ms = static_cast<int>(
                  std::clamp(wait_ms.value_or(default_wait_ms), std::int64_t{0}, std::int64_t{max_wait_ms}));
                request.valid = true;
            }
        }
        else if (op_read == *op) {
            request.op = Op::read;

            request.offset = get_unsigned(parsed, "offset");

            const auto limit = get_integer(parsed, "limit");
            request.limit = static_cast<std::size_t>(
              std::clamp(limit.value_or(default_read_limit), std::int64_t{1}, std::int64_t{max_read_limit}));
            request.valid = true;
        }
        else {
            request.error_detail = "unknown op";
        }

        return request;
    }

    nlohmann::json build_ok_reply(const std::int64_t id)
    {
        return nlohmann::json{
          {"id", id  },
          {"ok", true}
        };
    }

    nlohmann::json build_exec_reply(
      const std::int64_t id, const std::vector<std::string>& lines, const std::uint64_t last_line, const bool complete)
    {
        return nlohmann::json{
          {"id",        id       },
          {"ok",        true     },
          {"lines",     lines    },
          {"last_line", last_line},
          {"complete",  complete }
        };
    }

    nlohmann::json build_read_reply(
      const std::int64_t id, const std::vector<Line>& lines, const std::uint64_t oldest_line,
      const std::uint64_t last_line)
    {
        auto json_lines = nlohmann::json::array();
        for (const auto& line : lines) {
            json_lines.push_back(
              nlohmann::json{
                {"n",    line.number},
                {"text", line.text  }
            });
        }

        return nlohmann::json{
          {"id",          id                   },
          {"ok",          true                 },
          {"lines",       std::move(json_lines)},
          {"oldest_line", oldest_line          },
          {"last_line",   last_line            }
        };
    }

    nlohmann::json build_status_reply(const std::int64_t id, const Model::ServerStatus& status)
    {
        return nlohmann::json{
          {"id",     id                 },
          {"ok",     true               },
          {"status",
           {{"fps", status.fps},
            {"players", status.num_players},
            {"max", status.max_players},
            {"map", status.current_map}}}
        };
    }

    nlohmann::json build_error_reply(const std::int64_t id, const std::string_view error, const std::string_view detail)
    {
        auto reply = nlohmann::json{
          {"id",    id   },
          {"ok",    false},
          {"error", error}
        };
        if (!detail.empty()) {
            reply["detail"] = detail;
        }

        return reply;
    }
}
