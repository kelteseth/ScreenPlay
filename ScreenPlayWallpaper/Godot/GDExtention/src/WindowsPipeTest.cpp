// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "LocalSocket.h"

#define CATCH_CONFIG_MAIN
#include <catch2/catch_test_macros.hpp>

#ifdef _WIN32

TEST_CASE("Test LocalSocket (Windows named pipe) with Python echo server", "[LocalSocket][integration]")
{
    LocalSocket client;
    client.setEndpoint("ScreenPlayIPC");
    REQUIRE(client.connect());
    const int count = 100;

    SECTION("Ping server and expect ping back")
    {
        for (size_t i = 0; i < count; i++) {
            std::string message = "ping;";
            REQUIRE(client.write(message));

            std::string response;
            REQUIRE(client.read(response));
            REQUIRE(response == "pong;");
            std::cout << response << "ok\n";
        }
    }
}

#else

TEST_CASE("LocalSocket integration test placeholder", "[LocalSocket][integration]")
{
    WARN("LocalSocket integration test currently only runs on Windows with named pipes");
}

#endif
