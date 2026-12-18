#include "unix_rfid.h"

#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include <fcntl.h>
#include <poll.h>
#include <sys/file.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

UnixRfid::~UnixRfid()
{
    disconnect();
    if (listener >= 0) close(listener);
    if (socketPath) unlink(socketPath);
    if (lock >= 0) close(lock);
}

bool UnixRfid::listen(const char* path)
{
    sockaddr_un address{};
    if (path[0] != '/' || strlen(path) >= sizeof(address.sun_path)) {
        errno = EINVAL;
        return false;
    }

    address.sun_family = AF_UNIX;
    strcpy(address.sun_path, path);

    const std::string lockPath = std::string(path) + ".lock";
    lock = open(lockPath.c_str(), O_CREAT | O_RDWR | O_CLOEXEC | O_NOFOLLOW, 0600);
    if (lock < 0 || flock(lock, LOCK_EX | LOCK_NB) < 0) return false;

    struct stat existing{};
    if (lstat(path, &existing) == 0) {
        if (!S_ISSOCK(existing.st_mode) || existing.st_uid != geteuid()) {
            errno = EEXIST;
            return false;
        }
        const int probe = socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
        if (probe < 0) return false;
        const int result = connect(probe, reinterpret_cast<sockaddr*>(&address), sizeof(address));
        const int connectError = errno;
        close(probe);
        if (result == 0 || connectError != ECONNREFUSED) {
            errno = result == 0 ? EADDRINUSE : connectError;
            return false;
        }
        if (unlink(path) < 0) return false;
    } else if (errno != ENOENT) {
        return false;
    }

    listener = socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (listener < 0) return false;
    const mode_t previousMask = umask(0177);
    const int bound = bind(listener, reinterpret_cast<sockaddr*>(&address), sizeof(address));
    const int bindError = errno;
    umask(previousMask);
    if (bound < 0) {
        errno = bindError;
        return false;
    }
    socketPath = path;
    return ::listen(listener, 1) == 0;
}

bool UnixRfid::ready()
{
    if (client >= 0) {
        char byte;
        const ssize_t peek = recv(client, &byte, 1, MSG_PEEK | MSG_DONTWAIT);
        if (peek < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)) return true;
        disconnect();
    }

    client = accept4(listener, nullptr, nullptr, SOCK_CLOEXEC);
    if (client >= 0) {
        const timeval timeout{2, 0};
        if (setsockopt(client, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout)) < 0) disconnect();
    }
    // A replacement connection starts with the next card presentation.
    return false;
}

bool UnixRfid::exchange(const char* message, std::string& response)
{
    const std::string line = std::string(message) + '\n';
    for (size_t sent = 0; sent < line.size();) {
        const ssize_t count = send(client, line.data() + sent, line.size() - sent, MSG_NOSIGNAL);
        if (count < 0 && errno == EINTR) continue;
        if (count <= 0) {
            disconnect();
            return false;
        }
        sent += count;
    }

    using Clock = std::chrono::steady_clock;
    const auto deadline = Clock::now() + std::chrono::seconds(2);
    response.clear();
    while (response.size() < 1024) {
        const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - Clock::now());
        if (remaining.count() <= 0) break;
        pollfd readable{client, POLLIN, 0};
        const int result = poll(&readable, 1, remaining.count());
        if (result < 0 && errno == EINTR) continue;
        if (result <= 0) break;

        char buffer[256];
        const ssize_t count = recv(client, buffer, sizeof(buffer), MSG_DONTWAIT);
        if (count <= 0) break;
        response.append(buffer, count);
        const auto end = response.find('\n');
        if (end < 1024) {
            response.resize(end);
            printf("RFID socket: %s\n", response.c_str());
            return true;
        }
    }
    disconnect();
    return false;
}

void UnixRfid::disconnect()
{
    if (client >= 0) close(client);
    client = -1;
}
