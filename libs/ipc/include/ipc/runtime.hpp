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

#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace spdlog::sinks {
    class sink;
}

namespace Model {
    class ServerLoop;
}

namespace Ipc {
    class CommandTracker;
    class ConsoleHistory;
    class IpcServer;

    /**
     * @brief Owns the console bridge components of a single server instance.
     *
     * Created from the \c -ipcsock command line value. A null instance means
     * the bridge is disabled and the server behaves as without it.
     */
    class Runtime final {
      public:
        /**
         * @brief Creates the bridge runtime for the given socket path.
         *
         * Attaches the console history sink to the default logger, so engine
         * output is captured from the very start of the engine initialization.
         *
         * @param socket_path The \c -ipcsock command line value.
         *
         * @return The runtime, or \c nullptr when the bridge is disabled or
         * the socket path is unusable.
         */
        [[nodiscard]] static std::shared_ptr<Runtime> create(const std::optional<std::string>& socket_path);

        /// Stops the bridge and removes the socket file.
        ~Runtime();

        Runtime(const Runtime&) = delete;
        Runtime& operator=(const Runtime&) = delete;
        Runtime(Runtime&&) = delete;
        Runtime& operator=(Runtime&&) = delete;

        /**
         * @brief Starts the socket server once the server loop is available.
         *
         * @param server_loop The server loop used to execute console commands.
         */
        void start_server(const std::shared_ptr<Model::ServerLoop>& server_loop);

        /**
         * @brief Consumes the bridge's own console output.
         *
         * Must be installed as the engine console output filter (\c Core::set_output_filter).
         *
         * @param text The engine console output chunk.
         *
         * @return \c true if the chunk must be hidden from the console and the log.
         */
        [[nodiscard]] bool filter_output(std::string_view text);

      private:
        Runtime() = default;

        /// The Unix domain socket path.
        std::string socket_path_{};

        /// The console history fed by the logging pipeline.
        std::shared_ptr<ConsoleHistory> history_{};

        /// The tracker executing console commands.
        std::shared_ptr<CommandTracker> tracker_{};

        /// The history sink attached to the default logger.
        std::shared_ptr<spdlog::sinks::sink> sink_{};

        /// The socket server, created in \c start_server.
        std::unique_ptr<IpcServer> server_{};
    };
}
