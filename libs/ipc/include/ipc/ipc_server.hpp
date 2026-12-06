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

#include <memory>
#include <string>

namespace Model {
    class ServerLoop;
}

namespace Ipc {
    class CommandTracker;
    class ConsoleHistory;

    /**
     * @brief The state of a socket path checked before binding.
     */
    enum class SocketPathState {
        /// Nothing occupies the path (a stale socket left by a crashed server was removed).
        ready,

        /// A live server instance listens on the path.
        in_use,

        /// The path is occupied by something that is not a socket and must not be removed.
        not_a_socket
    };

    /**
     * @brief Unix domain socket server exposing the server console.
     *
     * Accepts JSON-lines requests, executes console commands through the server loop and serves
     * console history slices. The listener and every connected client run on their own threads, so
     * a slow request or a stuck client never blocks the others. Stopped on destruction.
     */
    class IpcServer final {
      public:
        /**
         * @brief Constructs the server.
         *
         * Must be called before the server loop starts running: the server subscribes to the
         * server status updates.
         *
         * @param socket_path The Unix domain socket path.
         * @param history The console history shared with the logging pipeline.
         * @param tracker The tracker executing console commands.
         * @param server_loop The server loop used to execute commands.
         */
        IpcServer(
          std::string socket_path, std::shared_ptr<ConsoleHistory> history, std::shared_ptr<CommandTracker> tracker,
          std::shared_ptr<Model::ServerLoop> server_loop);

        /// Stops the server and removes the socket file.
        ~IpcServer();

        IpcServer(const IpcServer&) = delete;
        IpcServer& operator=(const IpcServer&) = delete;
        IpcServer(IpcServer&&) = delete;
        IpcServer& operator=(IpcServer&&) = delete;

        /**
         * @brief Binds the socket and starts the listener thread.
         *
         * @return \c true if the server is listening.
         */
        bool start();

        /// Stops all server threads and removes the socket file.
        void stop() noexcept;

        /**
         * @brief Prepares the socket path for binding.
         *
         * A stale socket left behind by a crashed server is removed; anything else found at the
         * path is left untouched.
         *
         * @param socket_path The Unix domain socket path.
         *
         * @return The state of the path.
         */
        [[nodiscard]] static SocketPathState prepare_socket_path(const std::string& socket_path);

      private:
        /// The platform-specific server state.
        struct Impl;

        /// The platform-specific server state.
        std::unique_ptr<Impl> impl_;
    };
}
