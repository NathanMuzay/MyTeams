#pragma once
#include "Client.hpp"
#include "DataStore.hpp"
#include "Protocol.hpp"
#include <unordered_map>
#include <string>
#include <vector>
#include <poll.h>

class Server {
public:
    explicit Server(int port);
    ~Server();

    // Non-copyable
    Server(const Server&)            = delete;
    Server& operator=(const Server&) = delete;

    void run();
    void shutdown();
    void saveState();   // called by signal handler

    // ── Messaging helpers (used by command methods) ───────────
    void sendTo(Client& c, const std::string& msg);
    void sendError(Client& c, int err_code, const std::string& msg);
    void sendOk(Client& c);

    // Broadcast to all logged-in clients
    void broadcast(const std::string& msg, int except_fd = -1);
    // Broadcast to subscribers of a team
    void broadcastTeam(const std::string& team_uuid,
                       const std::string& msg, int except_fd = -1);

    // Lookup a logged-in client by user UUID
    Client* findClientByUuid(const std::string& user_uuid);

    DataStore& data() { return _data; }

private:
    // ── Network ─────────────────────────────────────────────────
    int  _listen_fd;
    int  _port;
    std::unordered_map<int, Client> _clients;  // fd → Client

    void _acceptClient();
    void _readClient(int fd);
    void _writeClient(int fd);
    void _disconnectClient(int fd);

    // ── Data ────────────────────────────────────────────────────
    DataStore _data;

    // ── Dispatcher (defined in commands/CmdDispatch.cpp) ────────
    void _dispatch(Client& c, const std::string& line);

    // ── Command handlers ────────────────────────────────────────
    // Implemented in commands/Cmd*.cpp — each receives (client, args)
    void _cmdLogin      (Client&, const std::vector<std::string>&);
    void _cmdLogout     (Client&, const std::vector<std::string>&);
    void _cmdUsers      (Client&, const std::vector<std::string>&);
    void _cmdUser       (Client&, const std::vector<std::string>&);
    void _cmdSend       (Client&, const std::vector<std::string>&);
    void _cmdMessages   (Client&, const std::vector<std::string>&);
    void _cmdSubscribe  (Client&, const std::vector<std::string>&);
    void _cmdSubscribed (Client&, const std::vector<std::string>&);
    void _cmdUnsubscribe(Client&, const std::vector<std::string>&);
    void _cmdUse        (Client&, const std::vector<std::string>&);
    void _cmdCreate     (Client&, const std::vector<std::string>&);
    void _cmdList       (Client&, const std::vector<std::string>&);
    void _cmdInfo       (Client&, const std::vector<std::string>&);
};
