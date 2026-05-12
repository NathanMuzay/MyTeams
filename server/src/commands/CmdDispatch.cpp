#include "../../include/Server.hpp"

using namespace Protocol;

void Server::_dispatch(Client& c, const std::string& line) {
    auto tokens = Protocol::parseLine(line);
    if (tokens.empty()) return;

    int code = std::stoi(tokens[0]);
    std::vector<std::string> args(tokens.begin() + 1, tokens.end());

    // LOGIN is allowed before authentication
    if (code == CMD_LOGIN) {
        _cmdLogin(c, args);
        return;
    }

    if (!c.isLoggedIn()) {
        sendError(c, ERR_NOT_LOGGED_IN, "not logged in");
        return;
    }

    switch (code) {
        case CMD_LOGOUT:      _cmdLogout      (c, args); break;
        case CMD_USERS:       _cmdUsers       (c, args); break;
        case CMD_USER:        _cmdUser        (c, args); break;
        case CMD_SEND:        _cmdSend        (c, args); break;
        case CMD_MESSAGES:    _cmdMessages    (c, args); break;
        case CMD_SUBSCRIBE:   _cmdSubscribe   (c, args); break;
        case CMD_SUBSCRIBED:  _cmdSubscribed  (c, args); break;
        case CMD_UNSUBSCRIBE: _cmdUnsubscribe (c, args); break;
        case CMD_USE:         _cmdUse         (c, args); break;
        case CMD_CREATE:      _cmdCreate      (c, args); break;
        case CMD_LIST:        _cmdList        (c, args); break;
        case CMD_INFO:        _cmdInfo        (c, args); break;
        default:
            sendError(c, ERR_UNKNOWN_CMD, "unknown command");
    }
}
