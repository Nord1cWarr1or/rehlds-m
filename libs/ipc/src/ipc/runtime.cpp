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

#include "ipc/runtime.hpp"
#include "ipc/command_tracker.hpp"
#include "ipc/console_history.hpp"
#include "ipc/history_sink.hpp"
#include "ipc/ipc_server.hpp"
#include "util/logger.hpp"
#include <spdlog/logger.h>

namespace Ipc {
    std::shared_ptr<Runtime> Runtime::create(const std::optional<std::string>& socket_path)
    {
#ifdef _WIN32
        (void)socket_path;
        return nullptr;
#else
        if (!socket_path.has_value() || socket_path->empty()) {
            return nullptr;
        }

        constexpr std::size_t max_socket_path_length = 108;
        if (socket_path->size() >= max_socket_path_length) {
            Util::log_error(
              "IPC socket path is too long ({} characters, maximum is {}): {}", socket_path->size(),
              max_socket_path_length - 1, *socket_path);
            return nullptr;
        }

        switch (IpcServer::prepare_socket_path(*socket_path)) {
            case SocketPathState::ready: break;

            case SocketPathState::in_use:
                Util::log_error("IPC socket '{}' is already in use by another server instance", *socket_path);
                return nullptr;

            case SocketPathState::not_a_socket:
                Util::log_error("IPC socket path '{}' is occupied by a file that is not a socket", *socket_path);
                return nullptr;
        }

        auto runtime = std::shared_ptr<Runtime>(new Runtime());
        runtime->socket_path_ = *socket_path;
        runtime->history_ = std::make_shared<ConsoleHistory>();
        runtime->tracker_ = std::make_shared<CommandTracker>(runtime->history_);

        runtime->sink_ = std::make_shared<HistorySinkMt>(runtime->history_);
        spdlog::default_logger()->sinks().push_back(runtime->sink_);

        return runtime;
#endif
    }

    Runtime::~Runtime() = default;

    void Runtime::start_server(const std::shared_ptr<Model::ServerLoop>& server_loop)
    {
        if ((nullptr == server_loop) || (nullptr != server_)) {
            return;
        }

        server_ = std::make_unique<IpcServer>(socket_path_, history_, tracker_, server_loop);

        if (server_->start()) {
            Util::log_info("IPC console bridge is listening on '{}'\n", socket_path_);
        }
    }

    bool Runtime::filter_output(const std::string_view text)
    {
        return (nullptr != tracker_) && tracker_->filter_output(text);
    }
}
