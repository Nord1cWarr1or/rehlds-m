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
#include "ipc/console_history.hpp"
#include "model/server_status.hpp"
#include <gtest/gtest.h>
#include <string>

namespace {
    TEST(ProtocolTest, ParsesPingRequest)
    {
        const auto request = Ipc::parse_request(R"({"id": 7, "op": "ping"})");
        ASSERT_TRUE(request.valid);
        EXPECT_EQ(request.id, 7);
        EXPECT_EQ(request.op, Ipc::Op::ping);
    }

    TEST(ProtocolTest, ParsesStatusRequest)
    {
        const auto request = Ipc::parse_request(R"({"id": 1, "op": "status"})");
        ASSERT_TRUE(request.valid);
        EXPECT_EQ(request.op, Ipc::Op::status);
    }

    TEST(ProtocolTest, ParsesExecRequestWithDefaults)
    {
        const auto request = Ipc::parse_request(R"({"id": 2, "op": "exec", "cmd": "status"})");
        ASSERT_TRUE(request.valid);
        EXPECT_EQ(request.op, Ipc::Op::exec);
        EXPECT_EQ(request.cmd, "status");
        EXPECT_EQ(request.wait_ms, Ipc::default_wait_ms);
    }

    TEST(ProtocolTest, ParsesExecWaitWindow)
    {
        ASSERT_EQ(Ipc::parse_request(R"({"op": "exec", "cmd": "x", "wait_ms": 5000})").wait_ms, 5000);
        ASSERT_EQ(Ipc::parse_request(R"({"op": "exec", "cmd": "x", "wait_ms": 0})").wait_ms, 0);
        ASSERT_EQ(Ipc::parse_request(R"({"op": "exec", "cmd": "x", "wait_ms": -5})").wait_ms, 0);
        ASSERT_EQ(Ipc::parse_request(R"({"op": "exec", "cmd": "x", "wait_ms": 999999})").wait_ms, Ipc::max_wait_ms);
    }

    TEST(ProtocolTest, RejectsExecWithNewlineInCommand)
    {
        const auto request = Ipc::parse_request(R"({"op": "exec", "cmd": "one\n two"})");
        ASSERT_FALSE(request.valid);
        EXPECT_EQ(request.error_detail, "newline in cmd");
    }

    TEST(ProtocolTest, AcceptsTextualBackslashNInCommand)
    {
        const auto request = Ipc::parse_request(R"({"op": "exec", "cmd": "bot_quota 0\\nbot_quota 10"})");
        ASSERT_TRUE(request.valid);
        EXPECT_EQ(request.cmd, "bot_quota 0\\nbot_quota 10");
    }

    TEST(ProtocolTest, RejectsTooLongCommand)
    {
        const auto payload =
          std::string{"{\"op\": \"exec\", \"cmd\": \""} + std::string(Ipc::max_command_length + 1, 'a') + "\"}";
        const auto request = Ipc::parse_request(payload);
        ASSERT_FALSE(request.valid);
        EXPECT_EQ(request.error_detail, "cmd is too long");
    }

    TEST(ProtocolTest, RejectsMissingOrEmptyCommand)
    {
        EXPECT_EQ(Ipc::parse_request(R"({"op": "exec"})").error_detail, "missing or empty cmd");
        EXPECT_EQ(Ipc::parse_request(R"({"op": "exec", "cmd": ""})").error_detail, "missing or empty cmd");
    }

    TEST(ProtocolTest, ParsesReadRequest)
    {
        const auto request = Ipc::parse_request(R"({"id": 3, "op": "read", "offset": 12, "limit": 5})");
        ASSERT_TRUE(request.valid);
        ASSERT_TRUE(request.offset.has_value());
        EXPECT_EQ(*request.offset, 12);
        EXPECT_EQ(request.limit, 5);
    }

    TEST(ProtocolTest, ClampsReadLimit)
    {
        const auto zero = Ipc::parse_request(R"({"op": "read", "limit": 0})");
        EXPECT_EQ(zero.limit, std::size_t{1});

        const auto huge = Ipc::parse_request(R"({"op": "read", "limit": 100000})");
        EXPECT_EQ(huge.limit, Ipc::max_read_limit);
    }

    TEST(ProtocolTest, ReadWithoutOffsetHasNoOffset)
    {
        const auto request = Ipc::parse_request(R"({"op": "read"})");
        ASSERT_TRUE(request.valid);
        EXPECT_FALSE(request.offset.has_value());
        EXPECT_EQ(request.limit, Ipc::default_read_limit);
    }

    TEST(ProtocolTest, RejectsMalformedJson)
    {
        const auto request = Ipc::parse_request("{not json");
        ASSERT_FALSE(request.valid);
        EXPECT_EQ(request.error_detail, "invalid json");
    }

    TEST(ProtocolTest, RejectsNonObjectPayload)
    {
        const auto request = Ipc::parse_request("[1, 2, 3]");
        ASSERT_FALSE(request.valid);
        EXPECT_EQ(request.error_detail, "not an object");
    }

    TEST(ProtocolTest, RejectsMissingAndUnknownOp)
    {
        EXPECT_EQ(Ipc::parse_request(R"({"id": 1})").error_detail, "missing op");
        EXPECT_EQ(Ipc::parse_request(R"({"op": "destroy"})").error_detail, "unknown op");
    }

    TEST(ProtocolTest, BuildsOkReply)
    {
        const auto reply = Ipc::build_ok_reply(4);
        EXPECT_EQ(reply.dump(), R"({"id":4,"ok":true})");
    }

    TEST(ProtocolTest, BuildsExecReply)
    {
        const auto reply = Ipc::build_exec_reply(1, {"line one", "line two"}, 42, true);
        EXPECT_EQ(reply.dump(), R"({"complete":true,"id":1,"last_line":42,"lines":["line one","line two"],"ok":true})");
    }

    TEST(ProtocolTest, SerializesHistoryWithIllFormedEngineOutput)
    {
        // An ill-formed sequence reaching the JSON serializer aborts the server process
        Ipc::ConsoleHistory history{};
        history.append_chunk(std::string{"say \xED\xA0\x80 \xE0\x80\x80 \xF4\x90\x80\x80 \xC0\xAF \xFF\n"});

        const auto slice = history.read(std::nullopt, 10);
        const auto text = Ipc::build_read_reply(1, slice.lines, slice.oldest_line, slice.last_line).dump();

        const auto parsed = nlohmann::json::parse(text, nullptr, false);
        ASSERT_FALSE(parsed.is_discarded());
        EXPECT_EQ(parsed["lines"].size(), 1);
    }

    TEST(ProtocolTest, BuildsReadReply)
    {
        const std::vector<Ipc::Line> lines{
          {2, "second"},
          {3, "third" }
        };
        const auto reply = Ipc::build_read_reply(5, lines, 1, 3);
        EXPECT_EQ(
          reply.dump(),
          R"({"id":5,"last_line":3,"lines":[{"n":2,"text":"second"},{"n":3,"text":"third"}],"ok":true,"oldest_line":1})");
    }

    TEST(ProtocolTest, BuildsStatusReply)
    {
        const Model::ServerStatus status{512.0F, 7, 32, "de_dust2"};
        const auto reply = Ipc::build_status_reply(6, status);
        EXPECT_EQ(reply.dump(), R"({"id":6,"ok":true,"status":{"fps":512.0,"map":"de_dust2","max":32,"players":7}})");
    }

    TEST(ProtocolTest, BuildsErrorReplyWithAndWithoutDetail)
    {
        const auto with_detail = Ipc::build_error_reply(9, "bad_request", "newline in cmd");
        EXPECT_EQ(with_detail.dump(), R"({"detail":"newline in cmd","error":"bad_request","id":9,"ok":false})");

        const auto without_detail = Ipc::build_error_reply(9, "bad_request", "");
        EXPECT_EQ(without_detail.dump(), R"({"error":"bad_request","id":9,"ok":false})");
    }
}
