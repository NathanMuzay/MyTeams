#include "../../include/Server.hpp"
extern "C" {
#include "logging_server.h"
}
#include <ctime>

using namespace Protocol;

void Server::_cmdUsers(Client& c, const std::vector<std::string>&)
{
    for (const auto& u : _data.users)
        sendTo(c, Msg(RES_USER).q(u.uuid).q(u.name).n(u.is_logged_in).str());
    sendOk(c);
}

void Server::_cmdUser(Client& c, const std::vector<std::string>& args)
{
    if (args.empty()) {
        sendError(c, ERR_BAD_ARGS, "usage: USER \"uuid\"");
        return;
    }
    const User* u = _data.findUserByUuid(args[0]);
    if (!u) {
        sendError(c, ERR_USER_NOT_FOUND, args[0]);  // pass UUID, not message
        return;
    }
    sendTo(c, Msg(RES_USER_INFO).q(u->uuid).q(u->name).n(u->is_logged_in).str());
    sendOk(c);
}

void Server::_cmdSend(Client& c, const std::vector<std::string>& args)
{
    if (args.size() < 2) {
        sendError(c, ERR_BAD_ARGS, "usage: SEND \"uuid\" \"message\"");
        return;
    }
    const User* dest = _data.findUserByUuid(args[0]);
    if (!dest) {
        sendError(c, ERR_USER_NOT_FOUND, args[0]);  // pass UUID
        return;
    }
    if (args[1].size() > MAX_BODY_LEN) {
        sendError(c, ERR_NAME_TOO_LONG, "message too long");
        return;
    }

    std::string uuid = newUuid();
    time_t      ts   = std::time(nullptr);
    _data.addMessage(uuid, c.userUuid(), dest->uuid, args[1], ts);

    server_event_private_message_sended(
        c.userUuid().c_str(), dest->uuid.c_str(), args[1].c_str());

    // Deliver to recipient if online
    Client* dst = findClientByUuid(dest->uuid);
    if (dst)
        sendTo(*dst, Msg(EVT_DM).q(c.userUuid()).q(args[1]).str());

    sendOk(c);
}

void Server::_cmdMessages(Client& c, const std::vector<std::string>& args)
{
    if (args.empty()) {
        sendError(c, ERR_BAD_ARGS, "usage: MESSAGES \"uuid\"");
        return;
    }
    const User* other = _data.findUserByUuid(args[0]);
    if (!other) {
        sendError(c, ERR_USER_NOT_FOUND, args[0]);  // pass UUID
        return;
    }
    for (const auto& m : _data.messages) {
        bool mine = (m.sender_uuid   == c.userUuid() &&
                     m.receiver_uuid == other->uuid) ||
                    (m.sender_uuid   == other->uuid  &&
                     m.receiver_uuid == c.userUuid());
        if (mine)
            sendTo(c, Msg(RES_MESSAGE)
                       .q(m.sender_uuid).n(m.timestamp).q(m.body).str());
    }
    sendOk(c);
}
