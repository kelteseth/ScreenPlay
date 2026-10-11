// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#pragma once

#include <memory>
#include <string>

/// @brief Cross-platform local socket abstraction used to communicate with ScreenPlay.
class LocalSocket {
public:
    LocalSocket();
    ~LocalSocket();

    LocalSocket(const LocalSocket&) = delete;
    LocalSocket& operator=(const LocalSocket&) = delete;
    LocalSocket(LocalSocket&&) noexcept;
    LocalSocket& operator=(LocalSocket&&) noexcept;

    /// @brief Set the endpoint identifier (pipe name on Windows, filesystem path on Unix).
    void setEndpoint(const std::string& endpoint);

    /// @brief Attempt to establish the connection.
    [[nodiscard]] bool connect();

    /// @brief True if the platform handle is currently valid.
    [[nodiscard]] bool isConnected() const;

    /// @brief Read the next message without blocking. Returns false if no message is available.
    [[nodiscard]] bool read(std::string& outMessage);

    /// @brief Write a message to the socket.
    [[nodiscard]] bool write(const std::string& message);

    /// @brief Close the socket and release any resources.
    void close();

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};
