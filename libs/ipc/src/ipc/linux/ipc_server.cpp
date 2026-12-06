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

#include "ipc/ipc_server.hpp"
#include "ipc/command_tracker.hpp"
#include "ipc/console_history.hpp"
#include "ipc/protocol.hpp"
#include "model/server_loop.hpp"
#include "model/server_status.hpp"
#include "util/linux/system/error.hpp"
#include "util/logger.hpp"
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <array>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <list>
#include <mutex>
#include <optional>
#include <poll.h>
#include <string_view>
#include <thread>
#include <unistd.h>
#include <utility>

namespace {
    /// The maximum number of simultaneously connected clients.
    constexpr std::size_t max_clients = 4;

    /// The size of a single receive call.
    constexpr std::size_t receive_buffer_size = 4096;

    /// The maximum size of a single request line; requests are small, a longer line is garbage.
    constexpr std::size_t max_request_length = 64 * 1024;

    /// The poll timeout, keeping the threads responsive to shutdown.
    constexpr auto poll_timeout_ms = 200;

    /// The send timeout, dropping clients that stop reading their replies.
    constexpr auto send_timeout_seconds = 5;

    /**
     * @brief Fills a Unix domain socket address.
     *
     * The path length is validated by the runtime before the server is created.
     */
    ::sockaddr_un make_address(const std::string& socket_path) noexcept
    {
        ::sockaddr_un address{};
        address.sun_family = AF_UNIX;
        socket_path.copy(address.sun_path, sizeof(address.sun_path) - 1);

        return address;
    }

    /// Sends the whole buffer; \c false when the client is gone or stopped reading.
    bool send_all(const int client_fd, std::string_view data) noexcept
    {
        while (!data.empty()) {
            const auto sent = ::send(client_fd, data.data(), data.size(), MSG_NOSIGNAL);

            if (sent < 0) {
                if (EINTR == errno) {
                    continue;
                }

                return false;
            }

            data.remove_prefix(static_cast<std::size_t>(sent));
        }

        return true;
    }
}

namespace Ipc {
    struct IpcServer::Impl {
        /**
         * @brief A connected client served by its own thread.
         */
        struct Client {
            /// The client socket file descriptor, owned by the client thread.
            int fd{-1};

            /// The thread serving the client.
            std::thread thread{};

            /// Set by the client thread right before it exits.
            std::atomic<bool> finished{false};
        };

        /// Sends a JSON reply followed by a newline; \c false when the client must be dropped.
        bool reply(int client_fd, const nlohmann::json& message) const;

        /// Handles a single request line; \c false when the client must be dropped.
        bool handle_line(int client_fd, std::string_view line);

        /// Executes a console command and replies with its output.
        bool handle_exec(int client_fd, const Request& request);

        /// Replies with a slice of the console history.
        bool handle_read(int client_fd, const Request& request) const;

        /// Replies with the latest server status.
        bool handle_status(int client_fd, const Request& request) const;

        /// Accepts a pending connection, rejecting excess clients.
        void accept_client();

        /// Joins the threads of disconnected clients.
        void reap_clients(bool all);

        /// The client thread body.
        void serve_client(int client_fd);

        /// The listener thread body.
        void run();

        /// The Unix domain socket path.
        std::string socket_path{};

        /// The console history shared with the logging pipeline.
        std::shared_ptr<ConsoleHistory> history{};

        /// The tracker executing console commands.
        std::shared_ptr<CommandTracker> tracker{};

        /// The server loop used to execute console commands.
        std::shared_ptr<Model::ServerLoop> server_loop{};

        /// The server status listener registration.
        std::optional<Model::ServerLoop::Handle> status_listener{};

        /// The mutex guarding the server status copy.
        mutable std::mutex status_mutex{};

        /// The latest server status, copied on the server thread.
        Model::ServerStatus status{};

        /// The listener thread.
        std::thread thread{};

        /// The shutdown flag observed by all server threads.
        std::atomic<bool> running{false};

        /// The listening socket file descriptor.
        int listen_fd{-1};

        /// The connected clients, accessed by the listener thread only.
        std::list<Client> clients{};
    };

    bool IpcServer::Impl::reply(const int client_fd, const nlohmann::json& message) const
    {
        auto data = message.dump();
        data.push_back('\n');

        return send_all(client_fd, data);
    }

    bool IpcServer::Impl::handle_line(const int client_fd, const std::string_view line)
    {
        const auto request = parse_request(line);

        if (!request.valid) {
            return reply(client_fd, build_error_reply(request.id, "bad_request", request.error_detail));
        }

        switch (request.op) {
            case Op::exec: return handle_exec(client_fd, request);
            case Op::read: return handle_read(client_fd, request);
            case Op::status: return handle_status(client_fd, request);
            case Op::ping: return reply(client_fd, build_ok_reply(request.id));
        }

        return true;
    }

    bool IpcServer::Impl::handle_exec(const int client_fd, const Request& request)
    {
        const auto enqueue = [this](std::string text) {
            server_loop->enqueue_input(std::move(text));
        };

        const auto result = tracker->execute(enqueue, request.cmd, std::chrono::milliseconds{request.wait_ms}, [this] {
            return !running;
        });

        return reply(client_fd, build_exec_reply(request.id, result.lines, result.last_line, result.complete));
    }

    bool IpcServer::Impl::handle_read(const int client_fd, const Request& request) const
    {
        const auto slice = history->read(request.offset, request.limit);

        return reply(client_fd, build_read_reply(request.id, slice.lines, slice.oldest_line, slice.last_line));
    }

    bool IpcServer::Impl::handle_status(const int client_fd, const Request& request) const
    {
        Model::ServerStatus snapshot{};
        {
            const auto lock = std::lock_guard{status_mutex};
            snapshot = status;
        }

        return reply(client_fd, build_status_reply(request.id, snapshot));
    }

    void IpcServer::Impl::accept_client()
    {
        const auto client_fd = ::accept4(listen_fd, nullptr, nullptr, SOCK_CLOEXEC);
        if (client_fd < 0) {
            return;
        }

        if (clients.size() >= max_clients) {
            send_all(client_fd, build_error_reply(0, "too_many_clients", "").dump() + '\n');
            ::close(client_fd);
            return;
        }

        constexpr ::timeval send_timeout{send_timeout_seconds, 0};
        ::setsockopt(client_fd, SOL_SOCKET, SO_SNDTIMEO, &send_timeout, sizeof(send_timeout));

        auto& client = clients.emplace_back();
        client.fd = client_fd;
        client.thread = std::thread([this, &client] {
            serve_client(client.fd);
            client.finished = true;
        });
    }

    void IpcServer::Impl::reap_clients(const bool all)
    {
        for (auto client = clients.begin(); client != clients.end();) {
            if (all || client->finished) {
                if (client->thread.joinable()) {
                    client->thread.join();
                }

                client = clients.erase(client);
            }
            else {
                ++client;
            }
        }
    }

    void IpcServer::Impl::serve_client(const int client_fd)
    {
        std::array<char, receive_buffer_size> buffer{};
        std::string pending{};

        while (running) {
            ::pollfd descriptor{client_fd, POLLIN, 0};
            const auto ready = ::poll(&descriptor, 1, poll_timeout_ms);

            if (ready < 0) {
                if (EINTR == errno) {
                    continue;
                }

                break;
            }

            if (0 == ready) {
                continue;
            }

            const auto received = ::recv(client_fd, buffer.data(), buffer.size(), 0);

            if (received < 0) {
                if ((EINTR == errno) || (EAGAIN == errno)) {
                    continue;
                }

                break;
            }

            if (0 == received) {
                break;
            }

            pending.append(buffer.data(), static_cast<std::size_t>(received));

            auto alive = true;
            std::size_t start = 0;

            for (auto newline = pending.find('\n'); alive && (std::string::npos != newline);
                 newline = pending.find('\n', start)) {
                alive = handle_line(client_fd, std::string_view{pending}.substr(start, newline - start));
                start = newline + 1;
            }

            pending.erase(0, start);

            if (alive && (pending.size() > max_request_length)) {
                reply(client_fd, build_error_reply(0, "bad_request", "message too large"));
                alive = false;
            }

            if (!alive) {
                break;
            }
        }

        ::close(client_fd);
    }

    void IpcServer::Impl::run()
    {
        while (running) {
            reap_clients(false);

            ::pollfd descriptor{listen_fd, POLLIN, 0};
            const auto ready = ::poll(&descriptor, 1, poll_timeout_ms);

            if (running && (ready > 0) && ((descriptor.revents & POLLIN) != 0)) {
                accept_client();
            }
        }

        reap_clients(true);
        ::close(listen_fd);
        listen_fd = -1;
        ::unlink(socket_path.c_str());
    }

    IpcServer::IpcServer(
      std::string socket_path, std::shared_ptr<ConsoleHistory> history, std::shared_ptr<CommandTracker> tracker,
      std::shared_ptr<Model::ServerLoop> server_loop) :
      impl_(std::make_unique<Impl>())
    {
        impl_->socket_path = std::move(socket_path);
        impl_->history = std::move(history);
        impl_->tracker = std::move(tracker);
        impl_->server_loop = std::move(server_loop);

        // Invoked on the server thread; copying keeps the status readable from the client threads
        impl_->status_listener =
          impl_->server_loop->append_listener([impl = impl_.get()](const Model::ServerLoopEvent event) {
              if (Model::ServerLoopEvent::status_updated == event) {
                  const auto lock = std::lock_guard{impl->status_mutex};
                  impl->status = impl->server_loop->get_status();
              }
          });
    }

    IpcServer::~IpcServer()
    {
        stop();

        if (impl_->status_listener.has_value()) {
            impl_->server_loop->remove_listener(*impl_->status_listener);
        }
    }

    bool IpcServer::start()
    {
        if (impl_->running) {
            return true;
        }

        impl_->listen_fd = ::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
        if (impl_->listen_fd < 0) {
            Util::log_error("Failed to create the IPC socket: {}", Util::get_last_error_string());
            return false;
        }

        const auto address = make_address(impl_->socket_path);

        // The socket file is created by bind; the mask makes it accessible to the owner only from the start
        const auto previous_mask = ::umask(S_IXUSR | S_IRWXG | S_IRWXO);
        const auto bound = ::bind(impl_->listen_fd, reinterpret_cast<const ::sockaddr*>(&address), sizeof(address));
        ::umask(previous_mask);

        if ((0 != bound) || (0 != ::listen(impl_->listen_fd, SOMAXCONN))) {
            Util::log_error(
              "Failed to listen on the IPC socket '{}': {}", impl_->socket_path, Util::get_last_error_string());
            ::close(impl_->listen_fd);
            impl_->listen_fd = -1;

            if (0 == bound) {
                ::unlink(impl_->socket_path.c_str());
            }

            return false;
        }

        impl_->running = true;
        impl_->thread = std::thread([impl = impl_.get()] {
            impl->run();
        });

        return true;
    }

    void IpcServer::stop() noexcept
    {
        if (!impl_->running.exchange(false)) {
            return;
        }

        if (impl_->thread.joinable()) {
            impl_->thread.join();
        }
    }

    SocketPathState IpcServer::prepare_socket_path(const std::string& socket_path)
    {
        struct ::stat file_info{};

        if (0 != ::lstat(socket_path.c_str(), &file_info)) {
            return SocketPathState::ready;
        }

        if (!S_ISSOCK(file_info.st_mode)) {
            return SocketPathState::not_a_socket;
        }

        const auto probe_fd = ::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
        if (probe_fd < 0) {
            return SocketPathState::in_use;
        }

        const auto address = make_address(socket_path);
        const auto connected = ::connect(probe_fd, reinterpret_cast<const ::sockaddr*>(&address), sizeof(address));
        ::close(probe_fd);

        if (0 == connected) {
            return SocketPathState::in_use;
        }

        ::unlink(socket_path.c_str());

        return SocketPathState::ready;
    }
}
