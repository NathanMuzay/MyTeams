#include "../include/Server.hpp"
#include "../include/Persistence.hpp"
extern "C" {
#include "logging_server.h"
}
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <csignal>
#include <cerrno>
#include <cstring>
#include <iostream>

using namespace Protocol;

static Server* g_server = nullptr;

static void sigHandler(int) {
    if (g_server) {
        g_server->saveState();
        g_server->shutdown();
    }
    std::exit(0);
}

Server::Server(int port) : _listen_fd(-1), _port(port) {
    int opt = 1;
    _listen_fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (_listen_fd < 0)
        throw std::runtime_error("socket() failed");

    ::setsockopt(_listen_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family      = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port        = htons(port);

    if (::bind(_listen_fd,
               reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0)
        throw std::runtime_error(std::string("bind() failed: ") + strerror(errno));

    if (::listen(_listen_fd, 10) < 0)
        throw std::runtime_error("listen() failed");

    std::signal(SIGINT,  sigHandler);
    std::signal(SIGTERM, sigHandler);
    std::signal(SIGPIPE, SIG_IGN);

    g_server = this;
}

Server::~Server() {
    if (_listen_fd >= 0) ::close(_listen_fd);
}

void Server::shutdown() {
    for (auto& [fd, _] : _clients)
        ::close(fd);
    _clients.clear();
    if (_listen_fd >= 0) { ::close(_listen_fd); _listen_fd = -1; }
}

void Server::saveState() {
    Persistence::save(_data);
}

void Server::run() {
    while (true) {
        std::vector<struct pollfd> pollfds;
        pollfds.reserve(_clients.size() + 1);
        pollfds.push_back({_listen_fd, POLLIN, 0});

        for (auto& [fd, client] : _clients) {
            short events = POLLIN;
            if (client.hasPendingWrite()) events |= POLLOUT;
            pollfds.push_back({fd, events, 0});
        }

        int ret = ::poll(pollfds.data(),
                         static_cast<nfds_t>(pollfds.size()), -1);
        if (ret < 0) {
            if (errno == EINTR) continue;
            perror("poll");
            break;
        }

        if (pollfds[0].revents & POLLIN)
            _acceptClient();

        std::vector<int> to_close, to_read, to_write;
        for (size_t i = 1; i < pollfds.size(); ++i) {
            int fd    = pollfds[i].fd;
            short rev = pollfds[i].revents;
            if (rev & (POLLERR | POLLHUP | POLLNVAL))
                to_close.push_back(fd);
            else {
                if (rev & POLLIN)  to_read.push_back(fd);
                if (rev & POLLOUT) to_write.push_back(fd);
            }
        }
        for (int fd : to_close)  _disconnectClient(fd);
        for (int fd : to_read)   _readClient(fd);
        for (int fd : to_write)  _writeClient(fd);
    }
}

void Server::_acceptClient() {
    sockaddr_in addr{};
    socklen_t   len = sizeof(addr);
    int fd = ::accept(_listen_fd,
                      reinterpret_cast<sockaddr*>(&addr), &len);
    if (fd < 0) { perror("accept"); return; }

    auto [it, ok] = _clients.emplace(fd, Client(fd));
    if (!ok) { ::close(fd); return; }
}

void Server::_readClient(int fd) {
    auto it = _clients.find(fd);
    if (it == _clients.end()) return;
    Client& c = it->second;

    char buf[4096];
    int n = ::recv(fd, buf, sizeof(buf), 0);
    if (n <= 0) { _disconnectClient(fd); return; }

    c.appendRead(buf, n);
    for (auto& line : c.drainLines())
        _dispatch(c, line);
}

void Server::_writeClient(int fd) {
    auto it = _clients.find(fd);
    if (it == _clients.end()) return;
    Client& c = it->second;
    if (!c.hasPendingWrite()) return;

    int n = ::send(fd, c.writeData(), c.writeSize(), MSG_NOSIGNAL);
    if (n <= 0) { _disconnectClient(fd); return; }
    c.consumeWrite(static_cast<size_t>(n));
}

void Server::_disconnectClient(int fd) {
    auto it = _clients.find(fd);
    if (it == _clients.end()) return;
    Client& c = it->second;

    if (c.isLoggedIn()) {
        User* u = _data.findUserByUuid(c.userUuid());
        c.logout();
        if (u) {
            u->is_logged_in = false;
            std::string uuid = u->uuid;
            server_event_user_logged_out(uuid.c_str());
            broadcast(Msg(EVT_LOGOUT).q(uuid).q(u->name));
        }
    }
    ::close(fd);
    _clients.erase(it);
}

void Server::sendTo(Client& c, const std::string& msg) {
    c.send(msg);
}

void Server::sendError(Client& c, int err_code, const std::string& msg) {
    c.send(Msg(RES_ERROR).n(err_code).q(msg).str());
}

void Server::sendOk(Client& c) {
    c.send(Msg(RES_OK).str());
}

void Server::broadcast(const std::string& msg, int except_fd) {
    for (auto& [fd, client] : _clients) {
        if (fd == except_fd || !client.isLoggedIn()) continue;
        client.send(msg);
    }
}

void Server::broadcastTeam(const std::string& team_uuid,
    const std::string& msg, int except_fd)
{
    for (auto& [fd, client] : _clients) {
        if (fd == except_fd || !client.isLoggedIn()) continue;
        if (_data.isSubscribed(client.userUuid(), team_uuid))
            client.send(msg);
    }
}

Client* Server::findClientByUuid(const std::string& user_uuid) {
    for (auto& [fd, client] : _clients)
        if (client.isLoggedIn() && client.userUuid() == user_uuid)
            return &client;
    return nullptr;
}
