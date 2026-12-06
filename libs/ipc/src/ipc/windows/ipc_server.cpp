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

namespace Ipc {
    struct IpcServer::Impl {};

    IpcServer::IpcServer(
      std::string /* socket_path */, std::shared_ptr<ConsoleHistory> /* history */,
      std::shared_ptr<CommandTracker> /* tracker */, std::shared_ptr<Model::ServerLoop> /* server_loop */) :
      impl_(std::make_unique<Impl>())
    {
    }

    IpcServer::~IpcServer() = default;

    bool IpcServer::start()
    {
        return false;
    }

    void IpcServer::stop() noexcept
    {
    }

    SocketPathState IpcServer::prepare_socket_path(const std::string& /* socket_path */)
    {
        return SocketPathState::ready;
    }
}
