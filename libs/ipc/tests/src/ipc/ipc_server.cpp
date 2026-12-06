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
#include <gtest/gtest.h>

#ifndef _WIN32
  #include <sys/socket.h>
  #include <sys/stat.h>
  #include <sys/un.h>
  #include <cstdio>
  #include <string>
  #include <unistd.h>

namespace {
    std::string temp_path(const char* name)
    {
        return "/tmp/rehlds_ipc_test_" + std::to_string(::getpid()) + "_" + name;
    }

    bool exists(const std::string& path)
    {
        struct ::stat info{};
        return 0 == ::lstat(path.c_str(), &info);
    }

    int bind_socket(const std::string& path)
    {
        const auto fd = ::socket(AF_UNIX, SOCK_STREAM, 0);
        ::sockaddr_un address{};
        address.sun_family = AF_UNIX;
        path.copy(address.sun_path, sizeof(address.sun_path) - 1);
        ::bind(fd, reinterpret_cast<const ::sockaddr*>(&address), sizeof(address));

        return fd;
    }

    TEST(IpcServerTest, MissingPathIsReady)
    {
        EXPECT_EQ(Ipc::IpcServer::prepare_socket_path(temp_path("missing")), Ipc::SocketPathState::ready);
    }

    TEST(IpcServerTest, RegularFileIsNeverRemoved)
    {
        const auto path = temp_path("regular");
        std::fclose(std::fopen(path.c_str(), "w"));

        EXPECT_EQ(Ipc::IpcServer::prepare_socket_path(path), Ipc::SocketPathState::not_a_socket);
        EXPECT_TRUE(exists(path));

        ::unlink(path.c_str());
    }

    TEST(IpcServerTest, StaleSocketIsRemoved)
    {
        const auto path = temp_path("stale");
        ::close(bind_socket(path));
        ASSERT_TRUE(exists(path));

        EXPECT_EQ(Ipc::IpcServer::prepare_socket_path(path), Ipc::SocketPathState::ready);
        EXPECT_FALSE(exists(path));
    }

    TEST(IpcServerTest, LiveSocketIsInUse)
    {
        const auto path = temp_path("live");
        const auto fd = bind_socket(path);
        ASSERT_EQ(::listen(fd, 1), 0);

        EXPECT_EQ(Ipc::IpcServer::prepare_socket_path(path), Ipc::SocketPathState::in_use);
        EXPECT_TRUE(exists(path));

        ::close(fd);
        ::unlink(path.c_str());
    }
}
#endif
