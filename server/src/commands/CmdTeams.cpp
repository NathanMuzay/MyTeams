#include "../../include/Server.hpp"
extern "C" {
#include "logging_server.h"
}
#include <ctime>

using namespace Protocol;

// ── SUBSCRIBE ─────────────────────────────────────────────────────
void Server::_cmdSubscribe(Client& c, const std::vector<std::string>& args)
{
    if (args.empty()) {
        sendError(c, ERR_BAD_ARGS, "usage: SUBSCRIBE \"team_uuid\"");
        return;
    }
    Team* team = _data.findTeam(args[0]);
    if (!team) { sendError(c, ERR_TEAM_NOT_FOUND, args[0]); return; }

    if (_data.isSubscribed(c.userUuid(), team->uuid)) {
        sendError(c, ERR_ALREADY_SUBSCRIBED, "already subscribed");
        return;
    }
    _data.addSub(c.userUuid(), team->uuid);
    server_event_user_subscribed(team->uuid.c_str(), c.userUuid().c_str());

    sendTo(c, Msg(RES_SUBSCRIBED).q(c.userUuid()).q(team->uuid).str());
}

// ── SUBSCRIBED ────────────────────────────────────────────────────
void Server::_cmdSubscribed(Client& c, const std::vector<std::string>& args)
{
    if (args.empty()) {
        for (const auto& s : _data.subscriptions) {
            if (s.user_uuid != c.userUuid()) continue;
            const Team* t = _data.findTeam(s.team_uuid);
            if (t) sendTo(c, Msg(RES_TEAM).q(t->uuid).q(t->name)
                                           .q(t->description).str());
        }
    } else {
        Team* team = _data.findTeam(args[0]);
        if (!team) { sendError(c, ERR_TEAM_NOT_FOUND, args[0]); return; }
        for (const auto& s : _data.subscriptions) {
            if (s.team_uuid != team->uuid) continue;
            const User* u = _data.findUserByUuid(s.user_uuid);
            if (u) sendTo(c, Msg(RES_USER).q(u->uuid).q(u->name)
                                           .n(u->is_logged_in).str());
        }
    }
    sendOk(c);
}

// ── UNSUBSCRIBE ───────────────────────────────────────────────────
void Server::_cmdUnsubscribe(Client& c, const std::vector<std::string>& args)
{
    if (args.empty()) {
        sendError(c, ERR_BAD_ARGS, "usage: UNSUBSCRIBE \"team_uuid\"");
        return;
    }
    Team* team = _data.findTeam(args[0]);
    if (!team) { sendError(c, ERR_TEAM_NOT_FOUND, args[0]); return; }

    if (!_data.isSubscribed(c.userUuid(), team->uuid)) {
        sendError(c, ERR_NOT_SUBSCRIBED, "not subscribed");
        return;
    }
    _data.removeSub(c.userUuid(), team->uuid);
    server_event_user_unsubscribed(team->uuid.c_str(), c.userUuid().c_str());

    sendTo(c, Msg(RES_UNSUBSCRIBED).q(c.userUuid()).q(team->uuid).str());
}

// ── USE ───────────────────────────────────────────────────────────
void Server::_cmdUse(Client& c, const std::vector<std::string>& args)
{
    c.ctx().clear();
    if (args.empty()) { sendOk(c); return; }

    Team* team = _data.findTeam(args[0]);
    if (!team) { sendError(c, ERR_TEAM_NOT_FOUND, args[0]); return; }
    c.ctx().team_uuid = args[0];
    c.ctx().has_team  = true;

    if (args.size() >= 2) {
        Channel* ch = _data.findChannel(args[1]);
        if (!ch || ch->team_uuid != team->uuid) {
            sendError(c, ERR_CHANNEL_NOT_FOUND, args[1]);
            c.ctx().clear();
            return;
        }
        c.ctx().channel_uuid = args[1];
        c.ctx().has_channel  = true;
    }

    if (args.size() >= 3) {
        Thread* thr = _data.findThread(args[2]);
        if (!thr || thr->channel_uuid != c.ctx().channel_uuid) {
            sendError(c, ERR_THREAD_NOT_FOUND, args[2]);
            c.ctx().clear();
            return;
        }
        c.ctx().thread_uuid = args[2];
        c.ctx().has_thread  = true;
    }
    sendOk(c);
}

// ── CREATE ────────────────────────────────────────────────────────
void Server::_cmdCreate(Client& c, const std::vector<std::string>& args)
{
    const Context& ctx = c.ctx();
    time_t ts = std::time(nullptr);

    if (!ctx.has_team) {
        // ── Create team ──────────────────────────────────────────
        if (args.size() < 2) {
            sendError(c, ERR_BAD_ARGS, "usage: CREATE \"name\" \"desc\"");
            return;
        }
        if (args[0].size() > MAX_NAME_LEN) {
            sendError(c, ERR_NAME_TOO_LONG, "name too long");
            return;
        }
        // Check duplicate team name
        for (const auto& t : _data.teams) {
            if (t.name == args[0]) {
                sendError(c, ERR_ALREADY_EXISTS, args[0]);
                return;
            }
        }
        std::string uuid = newUuid();
        _data.addTeam(uuid, c.userUuid(), args[0], args[1]);
        _data.addSub(c.userUuid(), uuid); // auto-subscribe creator

        server_event_team_created(uuid.c_str(), args[0].c_str(),
                                  c.userUuid().c_str());

        // Confirm to creator
        sendTo(c, Msg(RES_TEAM_CREATED).q(uuid).q(args[0]).q(args[1]).str());

        // Per header: "Every logged user should receive this event (the creator too)"
        // → broadcast to ALL including creator
        broadcast(Msg(EVT_TEAM_CREATED).q(uuid).q(args[0]).q(args[1]).str());

    } else if (!ctx.has_channel) {
        // ── Create channel ───────────────────────────────────────
        if (args.size() < 2) {
            sendError(c, ERR_BAD_ARGS, "usage: CREATE \"name\" \"desc\"");
            return;
        }
        if (!_data.isSubscribed(c.userUuid(), ctx.team_uuid)) {
            sendError(c, ERR_NOT_SUBSCRIBED, "not subscribed");
            return;
        }
        // Check duplicate channel name in this team
        for (const auto& ch : _data.channels) {
            if (ch.team_uuid == ctx.team_uuid && ch.name == args[0]) {
                sendError(c, ERR_ALREADY_EXISTS, args[0]);
                return;
            }
        }
        std::string uuid = newUuid();
        _data.addChannel(uuid, ctx.team_uuid, args[0], args[1]);

        server_event_channel_created(ctx.team_uuid.c_str(), uuid.c_str(),
                                     args[0].c_str());

        sendTo(c, Msg(RES_CHANNEL_CREATED).q(uuid).q(args[0]).q(args[1]).str());

        // Others in team receive EVT (creator doesn't — channels are not team-wide news)
        broadcastTeam(ctx.team_uuid,
            Msg(EVT_CHAN_CREATED).q(uuid).q(ctx.team_uuid)
                                  .q(args[0]).q(args[1]).str(),
            c.fd());

    } else if (!ctx.has_thread) {
        // ── Create thread ────────────────────────────────────────
        if (args.size() < 2) {
            sendError(c, ERR_BAD_ARGS, "usage: CREATE \"title\" \"body\"");
            return;
        }
        if (!_data.isSubscribed(c.userUuid(), ctx.team_uuid)) {
            sendError(c, ERR_NOT_SUBSCRIBED, "not subscribed");
            return;
        }
        // Check duplicate thread title in this channel
        for (const auto& t : _data.threads) {
            if (t.channel_uuid == ctx.channel_uuid && t.title == args[0]) {
                sendError(c, ERR_ALREADY_EXISTS, args[0]);
                return;
            }
        }
        std::string uuid = newUuid();
        _data.addThread(uuid, ctx.channel_uuid, c.userUuid(),
                        args[0], args[1], ts);

        server_event_thread_created(ctx.channel_uuid.c_str(), uuid.c_str(),
            c.userUuid().c_str(), args[0].c_str(), args[1].c_str());

        sendTo(c, Msg(RES_THREAD_CREATED)
            .q(uuid).q(c.userUuid()).n(ts).q(args[0]).q(args[1]).str());

        broadcastTeam(ctx.team_uuid,
            Msg(EVT_THR_CREATED)
                .q(uuid).q(c.userUuid()).n(ts)
                .q(args[0]).q(args[1]).str(),
            c.fd());

    } else {
        // ── Create comment ───────────────────────────────────────
        if (args.empty()) {
            sendError(c, ERR_BAD_ARGS, "usage: CREATE \"body\"");
            return;
        }
        if (!_data.isSubscribed(c.userUuid(), ctx.team_uuid)) {
            sendError(c, ERR_NOT_SUBSCRIBED, "not subscribed");
            return;
        }
        std::string uuid = newUuid();
        _data.addComment(uuid, ctx.thread_uuid, c.userUuid(), args[0], ts);

        server_event_reply_created(ctx.thread_uuid.c_str(),
                                   c.userUuid().c_str(), args[0].c_str());

        sendTo(c, Msg(RES_REPLY_CREATED)
            .q(ctx.thread_uuid).q(c.userUuid()).n(ts).q(args[0]).str());

        broadcastTeam(ctx.team_uuid,
            Msg(EVT_REPLY_CREATED)
                .q(ctx.team_uuid).q(ctx.thread_uuid)
                .q(c.userUuid()).q(args[0]).str(),
            c.fd());
    }
}

// ── LIST ──────────────────────────────────────────────────────────
void Server::_cmdList(Client& c, const std::vector<std::string>&)
{
    const Context& ctx = c.ctx();

    if (!ctx.has_team) {
        for (const auto& t : _data.teams)
            sendTo(c, Msg(RES_TEAM).q(t.uuid).q(t.name)
                                    .q(t.description).str());
    } else if (!ctx.has_channel) {
        // Must be subscribed to list channels
        if (!_data.isSubscribed(c.userUuid(), ctx.team_uuid)) {
            sendError(c, ERR_NOT_SUBSCRIBED, "not subscribed");
            return;
        }
        for (const auto& ch : _data.channels)
            if (ch.team_uuid == ctx.team_uuid)
                sendTo(c, Msg(RES_CHANNEL).q(ch.uuid).q(ch.name)
                                           .q(ch.description).str());
    } else if (!ctx.has_thread) {
        if (!_data.isSubscribed(c.userUuid(), ctx.team_uuid)) {
            sendError(c, ERR_NOT_SUBSCRIBED, "not subscribed");
            return;
        }
        for (const auto& t : _data.threads)
            if (t.channel_uuid == ctx.channel_uuid)
                sendTo(c, Msg(RES_THREAD).q(t.uuid).q(t.creator_uuid)
                    .n(t.timestamp).q(t.title).q(t.body).str());
    } else {
        if (!_data.isSubscribed(c.userUuid(), ctx.team_uuid)) {
            sendError(c, ERR_NOT_SUBSCRIBED, "not subscribed");
            return;
        }
        for (const auto& cm : _data.comments)
            if (cm.thread_uuid == ctx.thread_uuid)
                sendTo(c, Msg(RES_COMMENT).q(ctx.thread_uuid)
                    .q(cm.creator_uuid).n(cm.timestamp).q(cm.body).str());
    }
    sendOk(c);
}

// ── INFO ──────────────────────────────────────────────────────────
void Server::_cmdInfo(Client& c, const std::vector<std::string>&)
{
    const Context& ctx = c.ctx();

    if (!ctx.has_team) {
        const User* u = _data.findUserByUuid(c.userUuid());
        if (u) sendTo(c, Msg(RES_USER_INFO).q(u->uuid).q(u->name)
                                            .n(u->is_logged_in).str());
    } else if (!ctx.has_channel) {
        const Team* t = _data.findTeam(ctx.team_uuid);
        if (t) sendTo(c, Msg(RES_TEAM_INFO).q(t->uuid).q(t->name)
                                            .q(t->description).str());
        else   sendError(c, ERR_TEAM_NOT_FOUND, ctx.team_uuid);
    } else if (!ctx.has_thread) {
        const Channel* ch = _data.findChannel(ctx.channel_uuid);
        if (ch) sendTo(c, Msg(RES_CHANNEL_INFO).q(ch->uuid).q(ch->name)
                                                .q(ch->description).str());
        else    sendError(c, ERR_CHANNEL_NOT_FOUND, ctx.channel_uuid);
    } else {
        const Thread* thr = _data.findThread(ctx.thread_uuid);
        if (thr) sendTo(c, Msg(RES_THREAD_INFO)
            .q(thr->uuid).q(thr->creator_uuid)
            .n(thr->timestamp).q(thr->title).q(thr->body).str());
        else     sendError(c, ERR_THREAD_NOT_FOUND, ctx.thread_uuid);
    }
    sendOk(c);
}
