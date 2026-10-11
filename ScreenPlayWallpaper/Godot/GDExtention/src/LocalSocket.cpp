// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#include "LocalSocket.h"

#include <iostream>
#include <utility>

#if defined(_WIN32)
#include <windows.h>
#else
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/un.h>
#include <unistd.h>
#endif

namespace {
constexpr size_t kReadBufferSize = 256;
#if !defined(_WIN32)
// How long write() waits for a full send buffer to drain. Messages are tiny, so
// a full buffer means the manager stopped reading - give up instead of
// stalling the Godot main thread.
constexpr int kWriteTimeoutMs = 250;
#endif
}

struct LocalSocket::Impl {
    Impl();
    ~Impl();

    void setEndpoint(const std::string& endpointValue);
    [[nodiscard]] bool connect();
    [[nodiscard]] bool isConnected() const;
    [[nodiscard]] bool read(std::string& outMessage);
    [[nodiscard]] bool write(const std::string& message);
    void close();

private:
    std::string m_endpoint;

#if defined(_WIN32)
    std::wstring m_endpointWide;
    HANDLE m_handle { INVALID_HANDLE_VALUE };
    OVERLAPPED m_overlappedRead { };
    OVERLAPPED m_overlappedWrite { };
    // An overlapped ReadFile keeps writing into its buffer after the call
    // returns ERROR_IO_PENDING, so the buffer must outlive read() and only one
    // read may be in flight at a time.
    char m_readBuffer[kReadBufferSize] { };
    bool m_readPending { false };

    [[nodiscard]] bool ensureOverlappedEvents();
    [[nodiscard]] bool finishRead(DWORD bytesRead, std::string& outMessage);
    void cancelPendingRead();
#else
    int m_fd { -1 };
    std::string m_unixPath;
    bool m_isNonBlocking { false };

    [[nodiscard]] bool configureSocket();
    [[nodiscard]] static std::string endpointToUnixPath(const std::string& endpoint);
#endif
};

LocalSocket::Impl::Impl()
{
#if defined(_WIN32)
    ZeroMemory(&m_overlappedRead, sizeof(m_overlappedRead));
    ZeroMemory(&m_overlappedWrite, sizeof(m_overlappedWrite));
    m_overlappedRead.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    m_overlappedWrite.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
#endif
}

LocalSocket::Impl::~Impl()
{
    close();
#if defined(_WIN32)
    if (m_overlappedRead.hEvent) {
        CloseHandle(m_overlappedRead.hEvent);
        m_overlappedRead.hEvent = nullptr;
    }
    if (m_overlappedWrite.hEvent) {
        CloseHandle(m_overlappedWrite.hEvent);
        m_overlappedWrite.hEvent = nullptr;
    }
#endif
}

void LocalSocket::Impl::setEndpoint(const std::string& endpointValue)
{
    m_endpoint = endpointValue;
#if defined(_WIN32)
    m_endpointWide.assign(m_endpoint.begin(), m_endpoint.end());
#else
    m_unixPath = endpointToUnixPath(endpointValue);
#endif
}

bool LocalSocket::Impl::connect()
{
#if defined(_WIN32)
    if (m_endpointWide.empty()) {
        std::cerr << "LocalSocket: empty pipe name" << std::endl;
        return false;
    }

    if (m_handle != INVALID_HANDLE_VALUE) {
        return true;
    }

    std::wstring fullPipeName = L"\\\\.\\pipe\\" + m_endpointWide;

    m_handle = CreateFileW(
        fullPipeName.c_str(),
        GENERIC_READ | GENERIC_WRITE,
        0,
        nullptr,
        OPEN_EXISTING,
        FILE_FLAG_OVERLAPPED,
        nullptr);

    if (m_handle == INVALID_HANDLE_VALUE) {
        std::cerr << "LocalSocket: failed to connect to pipe. Error: " << GetLastError() << std::endl;
        return false;
    }

    if (!ensureOverlappedEvents()) {
        close();
        return false;
    }

    return true;
#else
    if (m_unixPath.empty()) {
        std::cerr << "LocalSocket: empty unix socket path" << std::endl;
        return false;
    }

    if (m_fd != -1) {
        return true;
    }

    m_fd = ::socket(AF_UNIX, SOCK_STREAM, 0);
    if (m_fd == -1) {
        std::cerr << "LocalSocket: failed to create socket. Error: " << strerror(errno) << std::endl;
        return false;
    }

    sockaddr_un addr { };
    addr.sun_family = AF_UNIX;
    std::snprintf(addr.sun_path, sizeof(addr.sun_path), "%s", m_unixPath.c_str());

    if (::connect(m_fd, reinterpret_cast<const sockaddr*>(&addr), sizeof(sockaddr_un)) == -1) {
        std::cerr << "LocalSocket: failed to connect to unix socket at " << m_unixPath
                  << ". Error: " << strerror(errno) << std::endl;
        close();
        return false;
    }

    if (!configureSocket()) {
        close();
        return false;
    }

    return true;
#endif
}

bool LocalSocket::Impl::isConnected() const
{
#if defined(_WIN32)
    return m_handle != INVALID_HANDLE_VALUE;
#else
    return m_fd != -1;
#endif
}

#if defined(_WIN32)
bool LocalSocket::Impl::finishRead(DWORD bytesRead, std::string& outMessage)
{
    m_readPending = false;
    if (bytesRead == 0) {
        return false;
    }
    outMessage.assign(m_readBuffer, bytesRead);
    return true;
}

void LocalSocket::Impl::cancelPendingRead()
{
    if (!m_readPending) {
        return;
    }
    // Wait for the cancel to land so the kernel is done with m_readBuffer.
    DWORD bytesRead = 0;
    CancelIoEx(m_handle, &m_overlappedRead);
    GetOverlappedResult(m_handle, &m_overlappedRead, &bytesRead, TRUE);
    m_readPending = false;
}
#endif

bool LocalSocket::Impl::read(std::string& outMessage)
{
#if defined(_WIN32)
    if (m_handle == INVALID_HANDLE_VALUE) {
        return false;
    }

    DWORD bytesRead = 0;

    // Start a read only when none is in flight; otherwise poll the pending one.
    if (!m_readPending) {
        if (m_overlappedRead.hEvent) {
            ResetEvent(m_overlappedRead.hEvent);
        }
        m_overlappedRead.Offset = 0;
        m_overlappedRead.OffsetHigh = 0;

        if (ReadFile(m_handle, m_readBuffer, sizeof(m_readBuffer), &bytesRead, &m_overlappedRead)) {
            return finishRead(bytesRead, outMessage);
        }
        const DWORD error = GetLastError();
        if (error == ERROR_MORE_DATA) {
            // Message-mode pipe: the rest arrives with the next read.
            return finishRead(bytesRead, outMessage);
        }
        if (error == ERROR_BROKEN_PIPE) {
            std::cerr << "LocalSocket: pipe closed by server" << std::endl;
            close();
            return false;
        }
        if (error != ERROR_IO_PENDING) {
            std::cerr << "LocalSocket: ReadFile failed. Error: " << error << std::endl;
            return false;
        }
        m_readPending = true;
    }

    if (GetOverlappedResult(m_handle, &m_overlappedRead, &bytesRead, FALSE)) {
        return finishRead(bytesRead, outMessage);
    }
    const DWORD error = GetLastError();
    if (error == ERROR_IO_INCOMPLETE) {
        return false;
    }
    if (error == ERROR_MORE_DATA) {
        return finishRead(bytesRead, outMessage);
    }
    m_readPending = false;
    if (error == ERROR_BROKEN_PIPE) {
        std::cerr << "LocalSocket: pipe closed by server" << std::endl;
        close();
        return false;
    }
    std::cerr << "LocalSocket: overlapped read failed. Error: " << error << std::endl;
    return false;
#else
    if (m_fd == -1) {
        return false;
    }

    char buffer[kReadBufferSize];
    const ssize_t bytesRead = ::recv(m_fd, buffer, sizeof(buffer) - 1, MSG_DONTWAIT);
    if (bytesRead < 0) {
        if (errno == EAGAIN || errno == EWOULDBLOCK) {
            return false;
        }
        std::cerr << "LocalSocket: recv failed. Error: " << strerror(errno) << std::endl;
        return false;
    }

    if (bytesRead == 0) {
        std::cerr << "LocalSocket: unix socket closed by peer" << std::endl;
        close();
        return false;
    }

    buffer[bytesRead] = '\0';
    outMessage.assign(buffer, static_cast<size_t>(bytesRead));
    return true;
#endif
}

bool LocalSocket::Impl::write(const std::string& message)
{
#if defined(_WIN32)
    if (m_handle == INVALID_HANDLE_VALUE) {
        return false;
    }

    DWORD bytesWritten = 0;

    if (m_overlappedWrite.hEvent) {
        ResetEvent(m_overlappedWrite.hEvent);
    }
    m_overlappedWrite.Offset = 0;
    m_overlappedWrite.OffsetHigh = 0;
    if (!WriteFile(m_handle, message.c_str(), static_cast<DWORD>(message.size()), &bytesWritten, &m_overlappedWrite)) {
        if (GetLastError() != ERROR_IO_PENDING) {
            std::cerr << "LocalSocket: WriteFile failed. Error: " << GetLastError() << std::endl;
            return false;
        }
        if (WaitForSingleObject(m_overlappedWrite.hEvent, INFINITE) != WAIT_OBJECT_0) {
            std::cerr << "LocalSocket: WaitForSingleObject failed. Error: " << GetLastError() << std::endl;
            return false;
        }
        if (!GetOverlappedResult(m_handle, &m_overlappedWrite, &bytesWritten, FALSE)) {
            std::cerr << "LocalSocket: overlapped write failed. Error: " << GetLastError() << std::endl;
            return false;
        }
    }

    if (bytesWritten != message.size()) {
        std::cerr << "LocalSocket: partial write detected" << std::endl;
        return false;
    }

    return true;
#else
    if (m_fd == -1) {
        return false;
    }

    size_t totalWritten = 0;
    while (totalWritten < message.size()) {
        const ssize_t written = ::send(m_fd, message.data() + totalWritten,
            static_cast<int>(message.size() - totalWritten), MSG_DONTWAIT);
        if (written < 0) {
            if (errno == EINTR) {
                continue;
            }
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                pollfd pfd { m_fd, POLLOUT, 0 };
                const int ready = ::poll(&pfd, 1, kWriteTimeoutMs);
                if (ready > 0 || (ready < 0 && errno == EINTR)) {
                    continue;
                }
                std::cerr << "LocalSocket: send timed out, peer is not reading" << std::endl;
                // A partly sent message leaves the peer's frame stream broken.
                if (totalWritten > 0) {
                    close();
                }
                return false;
            }
            std::cerr << "LocalSocket: send failed. Error: " << strerror(errno) << std::endl;
            return false;
        }
        totalWritten += static_cast<size_t>(written);
    }

    return true;
#endif
}

void LocalSocket::Impl::close()
{
#if defined(_WIN32)
    if (m_handle != INVALID_HANDLE_VALUE) {
        cancelPendingRead();
        CloseHandle(m_handle);
        m_handle = INVALID_HANDLE_VALUE;
    }
    if (m_overlappedRead.hEvent) {
        ResetEvent(m_overlappedRead.hEvent);
    }
    if (m_overlappedWrite.hEvent) {
        ResetEvent(m_overlappedWrite.hEvent);
    }
#else
    if (m_fd != -1) {
        ::close(m_fd);
        m_fd = -1;
    }
    m_isNonBlocking = false;
#endif
}

#if defined(_WIN32)

bool LocalSocket::Impl::ensureOverlappedEvents()
{
    if (!m_overlappedRead.hEvent) {
        m_overlappedRead.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (!m_overlappedRead.hEvent) {
            std::cerr << "LocalSocket: failed to create read event. Error: " << GetLastError() << std::endl;
            return false;
        }
    }
    if (!m_overlappedWrite.hEvent) {
        m_overlappedWrite.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (!m_overlappedWrite.hEvent) {
            std::cerr << "LocalSocket: failed to create write event. Error: " << GetLastError() << std::endl;
            return false;
        }
    }
    return true;
}

#else
bool LocalSocket::Impl::configureSocket()
{
    if (m_fd == -1) {
        return false;
    }

    int flags = ::fcntl(m_fd, F_GETFL, 0);
    if (flags == -1) {
        std::cerr << "LocalSocket: fcntl(F_GETFL) failed. Error: " << strerror(errno) << std::endl;
        return false;
    }
    if (::fcntl(m_fd, F_SETFL, flags | O_NONBLOCK) == -1) {
        std::cerr << "LocalSocket: fcntl(F_SETFL) failed. Error: " << strerror(errno) << std::endl;
        return false;
    }
    m_isNonBlocking = true;

#ifdef SO_NOSIGPIPE
    int optval = 1;
    if (::setsockopt(m_fd, SOL_SOCKET, SO_NOSIGPIPE, &optval, sizeof(optval)) == -1) {
        std::cerr << "LocalSocket: setsockopt(SO_NOSIGPIPE) failed. Error: " << strerror(errno) << std::endl;
    }
#endif

    return true;
}

[[nodiscard]] std::string LocalSocket::Impl::endpointToUnixPath(const std::string& endpoint)
{
    if (endpoint.empty()) {
        return { };
    }

    if (!endpoint.empty() && endpoint.front() == '/') {
        return endpoint;
    }

    // Qt's QLocalServer places its socket in QDir::tempPath(), which on
    // macOS equals $TMPDIR (e.g. /var/folders/…/T/) — NOT /tmp/.
    // We must use the same directory so the Godot client connects to the
    // same socket the Qt server is listening on.
    std::string tmpDir;
    if (const char* env = std::getenv("TMPDIR")) {
        tmpDir = env;
        // Ensure trailing slash
        if (!tmpDir.empty() && tmpDir.back() != '/') {
            tmpDir += '/';
        }
    } else {
        tmpDir = "/tmp/";
    }

    std::string candidate = tmpDir + endpoint;
    constexpr size_t maxPath = sizeof(sockaddr_un { }.sun_path);
    if (candidate.size() >= maxPath) {
        candidate.resize(maxPath - 1);
    }
    return candidate;
}

#endif

LocalSocket::LocalSocket()
    : m_impl(std::make_unique<Impl>())
{
}

LocalSocket::~LocalSocket() = default;

LocalSocket::LocalSocket(LocalSocket&& other) noexcept = default;
LocalSocket& LocalSocket::operator=(LocalSocket&& other) noexcept = default;

void LocalSocket::setEndpoint(const std::string& endpoint)
{
    m_impl->setEndpoint(endpoint);
}

bool LocalSocket::connect()
{
    return m_impl->connect();
}

bool LocalSocket::isConnected() const
{
    return m_impl->isConnected();
}

bool LocalSocket::read(std::string& outMessage)
{
    return m_impl->read(outMessage);
}

bool LocalSocket::write(const std::string& message)
{
    return m_impl->write(message);
}

void LocalSocket::close()
{
    m_impl->close();
}
