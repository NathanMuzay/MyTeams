#include "../include/CliLoop.hpp"
#include "../../server/include/Protocol.hpp"
#include <iostream>
#include <sstream>

using namespace Protocol;

// ── Minimal quoted-arg parser ──────────────────────────────────────
// Returns empty vector on malformed input (unclosed quote).
static std::vector<std::string> parseArgs(const std::string& s) {
    std::vector<std::string> args;
    size_t i = 0;
    while (i < s.size()) {
        while (i < s.size() && s[i] == ' ') ++i;
        if (i >= s.size()) break;

        if (s[i] == '"') {
            ++i;
            size_t start = i;
            while (i < s.size() && s[i] != '"') ++i;
            if (i >= s.size()) return {}; // unclosed quote
            args.push_back(s.substr(start, i - start));
            ++i;
        } else {
            size_t start = i;
            while (i < s.size() && s[i] != ' ') ++i;
            args.push_back(s.substr(start, i - start));
        }
    }
    return args;
}

void cliPrintHelp() {
    std::cout
        << "Commands:\n"
        << "  /help\n"
        << "  /login \"username\"\n"
        << "  /logout\n"
        << "  /users\n"
        << "  /user \"uuid\"\n"
        << "  /send \"uuid\" \"message\"\n"
        << "  /messages \"uuid\"\n"
        << "  /subscribe \"team_uuid\"\n"
        << "  /subscribed [\"team_uuid\"]\n"
        << "  /unsubscribe \"team_uuid\"\n"
        << "  /use [\"team_uuid\" [\"channel_uuid\" [\"thread_uuid\"]]]\n"
        << "  /create ...\n"
        << "  /list\n"
        << "  /info\n";
}


void cliHandleInput(CliState& state, const std::string& line) {
    if (line.empty() || line[0] != '/') {
        if (!line.empty())
            std::cout << "[error] commands start with /\n";
        return;
    }

    // Split command name from rest
    size_t space = line.find(' ', 1);
    std::string cmd  = line.substr(1, space == std::string::npos
                                    ? std::string::npos : space - 1);
    std::string rest = space == std::string::npos ? "" : line.substr(space + 1);

    auto args = parseArgs(rest);
    if (args.empty() && !rest.empty()) {
        std::cout << "[error] missing closing quote\n";
        return;
    }

    // ── Command dispatch ──────────────────────────────────────────
    if (cmd == "help") {
        cliPrintHelp();

    } else if (cmd == "login") {
        if (args.size() < 1) { std::cout << "[error] /login \"username\"\n"; return; }
        cliSend(state, Msg(CMD_LOGIN).q(args[0]).str());

    } else if (cmd == "logout") {
        cliSend(state, Msg(CMD_LOGOUT).str());

    } else if (cmd == "users") {
        cliSend(state, Msg(CMD_USERS).str());

    } else if (cmd == "user") {
        if (args.size() < 1) { std::cout << "[error] /user \"uuid\"\n"; return; }
        cliSend(state, Msg(CMD_USER).q(args[0]).str());

    } else if (cmd == "send") {
        if (args.size() < 2) {
            std::cout << "[error] /send \"uuid\" \"message\"\n"; return;
        }
        cliSend(state, Msg(CMD_SEND).q(args[0]).q(args[1]).str());

    } else if (cmd == "messages") {
        if (args.size() < 1) { std::cout << "[error] /messages \"uuid\"\n"; return; }
        cliSend(state, Msg(CMD_MESSAGES).q(args[0]).str());

    } else if (cmd == "subscribe") {
        if (args.size() < 1) { std::cout << "[error] /subscribe \"team_uuid\"\n"; return; }
        cliSend(state, Msg(CMD_SUBSCRIBE).q(args[0]).str());

    } else if (cmd == "subscribed") {
        if (args.empty())
            cliSend(state, Msg(CMD_SUBSCRIBED).str());
        else
            cliSend(state, Msg(CMD_SUBSCRIBED).q(args[0]).str());

    } else if (cmd == "unsubscribe") {
        if (args.size() < 1) { std::cout << "[error] /unsubscribe \"team_uuid\"\n"; return; }
        cliSend(state, Msg(CMD_UNSUBSCRIBE).q(args[0]).str());

    } else if (cmd == "use") {
        // Update local context + send USE to server
        state.ctx().clear();
        Msg m(CMD_USE);
        if (!args.empty()) {
            m.q(args[0]);
            state.ctx().team_uuid = args[0];
            state.ctx().has_team  = true;
        }
        if (args.size() >= 2) {
            m.q(args[1]);
            state.ctx().channel_uuid = args[1];
            state.ctx().has_channel  = true;
        }
        if (args.size() >= 3) {
            m.q(args[2]);
            state.ctx().thread_uuid = args[2];
            state.ctx().has_thread  = true;
        }
        cliSend(state, m.str());

    } else if (cmd == "create") {
        if (args.empty()) { std::cout << "[error] /create needs arguments\n"; return; }
        Msg m(CMD_CREATE);
        m.q(args[0]);
        if (args.size() >= 2) m.q(args[1]);
        cliSend(state, m.str());

    } else if (cmd == "list") {
        cliSend(state, Msg(CMD_LIST).str());

    } else if (cmd == "info") {
        cliSend(state, Msg(CMD_INFO).str());

    } else {
        std::cout << "[error] unknown command: /" << cmd << '\n'
                  << "Type /help for the list of commands.\n";
    }
}
