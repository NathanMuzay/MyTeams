#include "../include/CliLoop.hpp"
extern "C" {
#include "logging_client.h"
}
#include "../../server/include/Protocol.hpp"
#include <iostream>
#include <cstdlib>

using namespace Protocol;

static const std::string& at(const std::vector<std::string>& v,
    size_t i, const std::string& def = "")
{
    return i < v.size() ? v[i] : def;
}
static long asLong(const std::string& s) {
    return s.empty() ? 0L : std::stol(s);
}

void cliHandleServerLine(CliState& state, const std::string& line) {
    if (line.empty()) return;

    auto tokens = Protocol::parseLine(line);
    if (tokens.empty()) return;

    int code = std::stoi(tokens[0]);
    static const std::string empty;

    switch (code) {

    // ── Generic OK ──────────────────────────────────────────────
    case RES_OK:
        // After LOGIN, may carry our UUID
        if (tokens.size() >= 2)
            state.setMyUuid(tokens[1]);
        break;

    // ── List items ───────────────────────────────────────────────
    case RES_USER:
        // "uuid" "name" is_logged_in
        if (tokens.size() >= 4)
            client_print_users(
                at(tokens,1).c_str(),
                at(tokens,2).c_str(),
                std::stoi(at(tokens,3,"0")));
        break;

    case RES_TEAM:
        if (tokens.size() >= 4)
            client_print_teams(
                at(tokens,1).c_str(),
                at(tokens,2).c_str(),
                at(tokens,3).c_str());
        break;

    case RES_CHANNEL:
        // uuid name desc
        if (tokens.size() >= 4)
            client_team_print_channels(
                at(tokens,1).c_str(),
                at(tokens,2).c_str(),
                at(tokens,3).c_str());
        break;

    case RES_THREAD:
        // uuid creator_uuid timestamp title body
        if (tokens.size() >= 6)
            client_channel_print_threads(
                at(tokens,1).c_str(),
                at(tokens,2).c_str(),
                static_cast<time_t>(asLong(at(tokens,3))),
                at(tokens,4).c_str(),
                at(tokens,5).c_str());
        break;

    case RES_COMMENT:
        // thread_uuid creator_uuid timestamp body
        if (tokens.size() >= 5)
            client_thread_print_replies(
                at(tokens,1).c_str(),
                at(tokens,2).c_str(),
                static_cast<time_t>(asLong(at(tokens,3))),
                at(tokens,4).c_str());
        break;

    case RES_MESSAGE:
        // sender_uuid timestamp body
        if (tokens.size() >= 4)
            client_private_message_print_messages(
                at(tokens,1).c_str(),
                static_cast<time_t>(asLong(at(tokens,2))),
                at(tokens,3).c_str());
        break;

    // ── Single info ───────────────────────────────────────────────
    case RES_USER_INFO:
        if (tokens.size() >= 4)
            client_print_user(
                at(tokens,1).c_str(),
                at(tokens,2).c_str(),
                std::stoi(at(tokens,3,"0")));
        break;

    case RES_TEAM_INFO:
        if (tokens.size() >= 4)
            client_print_team(
                at(tokens,1).c_str(),
                at(tokens,2).c_str(),
                at(tokens,3).c_str());
        break;

    case RES_CHANNEL_INFO:
        if (tokens.size() >= 4)
            client_print_channel(
                at(tokens,1).c_str(),
                at(tokens,2).c_str(),
                at(tokens,3).c_str());
        break;

    case RES_THREAD_INFO:
        // uuid creator_uuid timestamp title body
        if (tokens.size() >= 6)
            client_print_thread(
                at(tokens,1).c_str(),
                at(tokens,2).c_str(),
                static_cast<time_t>(asLong(at(tokens,3))),
                at(tokens,4).c_str(),
                at(tokens,5).c_str());
        break;

    // ── Creation confirmations ────────────────────────────────────
    case RES_TEAM_CREATED:
        if (tokens.size() >= 4)
            client_print_team_created(
                at(tokens,1).c_str(),
                at(tokens,2).c_str(),
                at(tokens,3).c_str());
        break;

    case RES_CHANNEL_CREATED:
        if (tokens.size() >= 4)
            client_print_channel_created(
                at(tokens,1).c_str(),
                at(tokens,2).c_str(),
                at(tokens,3).c_str());
        break;

    case RES_THREAD_CREATED:
        // uuid user_uuid timestamp title body
        if (tokens.size() >= 6)
            client_print_thread_created(
                at(tokens,1).c_str(),
                at(tokens,2).c_str(),
                static_cast<time_t>(asLong(at(tokens,3))),
                at(tokens,4).c_str(),
                at(tokens,5).c_str());
        break;

    case RES_REPLY_CREATED:
        // thread_uuid user_uuid timestamp body
        if (tokens.size() >= 5)
            client_print_reply_created(
                at(tokens,1).c_str(),
                at(tokens,2).c_str(),
                static_cast<time_t>(asLong(at(tokens,3))),
                at(tokens,4).c_str());
        break;

    case RES_SUBSCRIBED:
        if (tokens.size() >= 3)
            client_print_subscribed(
                at(tokens,1).c_str(),
                at(tokens,2).c_str());
        break;

    case RES_UNSUBSCRIBED:
        if (tokens.size() >= 3)
            client_print_unsubscribed(
                at(tokens,1).c_str(),
                at(tokens,2).c_str());
        break;

    // ── Errors ────────────────────────────────────────────────────
    case RES_ERROR: {
        int sub = tokens.size() >= 2 ? std::stoi(tokens[1]) : 0;
        switch (sub) {
            case ERR_USER_NOT_FOUND:
                client_error_unknown_user(
                    tokens.size() >= 3 ? at(tokens,2).c_str() : "?");
                break;
            case ERR_TEAM_NOT_FOUND:
                client_error_unknown_team(
                    tokens.size() >= 3 ? at(tokens,2).c_str() : "?");
                break;
            case ERR_CHANNEL_NOT_FOUND:
                client_error_unknown_channel(
                    tokens.size() >= 3 ? at(tokens,2).c_str() : "?");
                break;
            case ERR_THREAD_NOT_FOUND:
                client_error_unknown_thread(
                    tokens.size() >= 3 ? at(tokens,2).c_str() : "?");
                break;
            case ERR_ALREADY_EXISTS:
                client_error_already_exist();
                break;
            case ERR_NOT_LOGGED_IN:
            case ERR_NOT_SUBSCRIBED:
                client_error_unauthorized();
                break;
            default:
                // Other errors: print to stdout
                if (tokens.size() >= 3)
                    std::cout << "[error] " << tokens[2] << '\n';
                else
                    std::cout << "[error]\n";
                break;
        }
        break;
    }

    // ── Push events ───────────────────────────────────────────────
    case EVT_LOGIN:
        if (tokens.size() >= 3)
            client_event_logged_in(
                at(tokens,1).c_str(),
                at(tokens,2).c_str());
        break;

    case EVT_LOGOUT:
        if (tokens.size() >= 3)
            client_event_logged_out(
                at(tokens,1).c_str(),
                at(tokens,2).c_str());
        break;

    case EVT_DM:
        // sender_uuid body
        if (tokens.size() >= 3)
            client_event_private_message_received(
                at(tokens,1).c_str(),
                at(tokens,2).c_str());
        break;

    case EVT_TEAM_CREATED:
        if (tokens.size() >= 4)
            client_event_team_created(
                at(tokens,1).c_str(),
                at(tokens,2).c_str(),
                at(tokens,3).c_str());
        break;

    case EVT_CHAN_CREATED:
        // chan_uuid team_uuid name desc
        if (tokens.size() >= 5)
            client_event_channel_created(
                at(tokens,1).c_str(),
                at(tokens,3).c_str(),
                at(tokens,4).c_str());
        break;

    case EVT_THR_CREATED:
        // uuid user_uuid timestamp title body
        if (tokens.size() >= 6)
            client_event_thread_created(
                at(tokens,1).c_str(),
                at(tokens,2).c_str(),
                static_cast<time_t>(asLong(at(tokens,3))),
                at(tokens,4).c_str(),
                at(tokens,5).c_str());
        break;

    case EVT_REPLY_CREATED:
        // team_uuid thread_uuid user_uuid body
        if (tokens.size() >= 5)
            client_event_thread_reply_received(
                at(tokens,1).c_str(),
                at(tokens,2).c_str(),
                at(tokens,3).c_str(),
                at(tokens,4).c_str());
        break;

    default:
        break;
    }
}
