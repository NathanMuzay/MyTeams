#include "../include/CliLoop.hpp"
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <poll.h>
#include <cerrno>
#include <stdexcept>
#include <iostream>
#include <cstring>

int cliConnect(const char* ip, int port) {
    int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0)
        throw std::runtime_error(std::string("socket: ") + strerror(errno));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port   = htons(port);
    if (::inet_pton(AF_INET, ip, &addr.sin_addr) <= 0) {
        ::close(fd);
        throw std::runtime_error(std::string("invalid IP: ") + ip);
    }
    if (::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        ::close(fd);
        throw std::runtime_error(std::string("connect: ") + strerror(errno));
    }
    return fd;
}

void cliSend(CliState& state, const std::string& msg) {
    // Ensure the message ends with '\n'
    if (!msg.empty() && msg.back() == '\n')
        state.queueSend(msg);
    else
        state.queueSend(msg + '\n');
}

static void flushWrite(CliState& state) {
    while (state.hasPendingWrite()) {
        int n = ::send(state.sockFd(),
                       state.writeData(), state.writeSize(),
                       MSG_NOSIGNAL);
        if (n <= 0) break;
        state.consumeWrite(static_cast<size_t>(n));
    }
}

void cliRun(CliState& state) {
    while (state.running()) {
        struct pollfd fds[2];
        fds[0] = {STDIN_FILENO, POLLIN, 0};
        fds[1] = {state.sockFd(),
                  static_cast<short>(POLLIN |
                      (state.hasPendingWrite() ? POLLOUT : 0)),
                  0};

        int ret = ::poll(fds, 2, -1);
        if (ret < 0) {
            if (errno == EINTR) continue;
            perror("poll");
            break;
        }

        // Socket errors
        if (fds[1].revents & (POLLERR | POLLHUP | POLLNVAL)) {
            std::cout << "Server disconnected.\n";
            break;
        }
        // Flush writes
        if (fds[1].revents & POLLOUT)
            flushWrite(state);

        // Read from server
        if (fds[1].revents & POLLIN) {
            char buf[4096];
            int n = ::recv(state.sockFd(), buf, sizeof(buf), 0);
            if (n <= 0) {
                std::cout << "Server disconnected.\n";
                break;
            }
            state.appendSocketRead(buf, n);
            for (const auto& line : state.drainSocketLines())
                cliHandleServerLine(state, line);
        }

        // Read from stdin
        if (fds[0].revents & POLLIN) {
            char buf[4096];
            int n = ::read(STDIN_FILENO, buf, sizeof(buf));
            if (n <= 0) { state.stop(); break; }
            state.appendStdinRead(buf, n);
            for (const auto& line : state.drainStdinLines())
                cliHandleInput(state, line);
        }
    }
    ::close(state.sockFd());
}
