#include "../../include/Server.hpp"
extern "C" {
#include "logging_server.h"
}

using namespace Protocol;

void Server::_cmdLogin(Client& c, const std::vector<std::string>& args)
{
    if (args.empty()) {
        sendError(c, ERR_BAD_ARGS, "usage: LOGIN \"username\"");
        return;
    }
    if (c.isLoggedIn()) {
        sendError(c, ERR_ALREADY_LOGGED, "already logged in");
        return;
    }
    const std::string& name = args[0];
    if (name.size() > MAX_NAME_LEN) {
        sendError(c, ERR_NAME_TOO_LONG, "name too long");
        return;
    }

    User* u      = _data.findUserByName(name);
    bool  is_new = (u == nullptr);

    if (is_new) {
        std::string uuid = newUuid();
        u = &_data.addUser(uuid, name);
        server_event_user_created(u->uuid.c_str(), u->name.c_str());
    }

    c.login(u->uuid);
    u->is_logged_in = true;

    server_event_user_logged_in(u->uuid.c_str());

    // Ack with UUID — silent, just gives the client their UUID
    sendTo(c, Msg(RES_OK).q(u->uuid).str());

    // Broadcast EVT_LOGIN to ALL logged-in clients INCLUDING the one who just
    // logged in — per header: "When you log in you should also receive this event"
    broadcast(Msg(EVT_LOGIN).q(u->uuid).q(u->name));
}

void Server::_cmdLogout(Client& c, const std::vector<std::string>&)
{
    User* u = _data.findUserByUuid(c.userUuid());

    if (u) {
        u->is_logged_in = false;
        server_event_user_logged_out(u->uuid.c_str());

        // Per header: "you should also receive the event before quitting"
        // → send EVT_LOGOUT to ALL including the logging-out client, THEN 200
        broadcast(Msg(EVT_LOGOUT).q(u->uuid).q(u->name));
    }

    sendOk(c);
    c.logout();
}
