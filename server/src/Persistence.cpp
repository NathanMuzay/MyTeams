#include "../include/Persistence.hpp"
extern "C" {
#include "logging_server.h"
}
#include <fstream>
#include <sstream>
#include <iostream>
#include <cstdlib>

// ── Escaping ──────────────────────────────────────────────────────

std::string Persistence::escape(const std::string& s) {
    std::string r;
    r.reserve(s.size());
    for (char c : s) {
        if      (c == '\\') r += "\\\\";
        else if (c == '\t') r += "\\t";
        else if (c == '\n') r += "\\n";
        else                r += c;
    }
    return r;
}

std::string Persistence::unescape(const std::string& s) {
    std::string r;
    r.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\\' && i + 1 < s.size()) {
            ++i;
            switch (s[i]) {
                case '\\': r += '\\'; break;
                case 't':  r += '\t'; break;
                case 'n':  r += '\n'; break;
                default:   r += s[i]; break;
            }
        } else {
            r += s[i];
        }
    }
    return r;
}

std::vector<std::string> Persistence::splitFields(const std::string& line) {
    std::vector<std::string> fields;
    std::string field;
    bool escaped = false;

    for (size_t i = 0; i < line.size(); ++i) {
        char c = line[i];
        if (escaped) {
            switch (c) {
                case '\\': field += '\\'; break;
                case 't':  field += '\t'; break;
                case 'n':  field += '\n'; break;
                default:   field += c;   break;
            }
            escaped = false;
        } else if (c == '\\') {
            escaped = true;
        } else if (c == '\t') {
            fields.push_back(field);
            field.clear();
        } else {
            field += c;
        }
    }
    fields.push_back(field);
    return fields;
}

// ── Save ──────────────────────────────────────────────────────────

void Persistence::save(const DataStore& d, const std::string& dir) {
    std::system(("mkdir -p " + dir).c_str());
    std::ofstream f(dir + "/state.dat");
    if (!f) {
        std::cout << "persist: cannot write " << dir << "/state.dat\n";
        return;
    }

    auto e = [](const std::string& s){ return Persistence::escape(s); };

    for (const auto& u : d.users)
        f << "USER\t" << e(u.uuid) << '\t' << e(u.name) << '\n';

    for (const auto& t : d.teams)
        f << "TEAM\t" << e(t.uuid) << '\t' << e(t.creator_uuid)
          << '\t' << e(t.name) << '\t' << e(t.description) << '\n';

    for (const auto& c : d.channels)
        f << "CHAN\t" << e(c.uuid) << '\t' << e(c.team_uuid)
          << '\t' << e(c.name) << '\t' << e(c.description) << '\n';

    for (const auto& t : d.threads)
        f << "THRD\t" << e(t.uuid) << '\t' << e(t.channel_uuid)
          << '\t' << e(t.creator_uuid) << '\t' << t.timestamp
          << '\t' << e(t.title) << '\t' << e(t.body) << '\n';

    for (const auto& c : d.comments)
        f << "CMT\t"  << e(c.uuid) << '\t' << e(c.thread_uuid)
          << '\t' << e(c.creator_uuid) << '\t' << c.timestamp
          << '\t' << e(c.body) << '\n';

    for (const auto& s : d.subscriptions)
        f << "SUB\t" << e(s.user_uuid) << '\t' << e(s.team_uuid) << '\n';

    for (const auto& m : d.messages)
        f << "DM\t" << e(m.uuid) << '\t' << e(m.sender_uuid)
          << '\t' << e(m.receiver_uuid) << '\t' << m.timestamp
          << '\t' << e(m.body) << '\n';

    std::cout << "persist: state saved ("
              << d.users.size()         << " users, "
              << d.teams.size()         << " teams, "
              << d.channels.size()      << " channels, "
              << d.threads.size()       << " threads, "
              << d.comments.size()      << " comments, "
              << d.subscriptions.size() << " subs, "
              << d.messages.size()      << " DMs)\n";
}

// ── Load ──────────────────────────────────────────────────────────

void Persistence::load(DataStore& d, const std::string& dir) {
    std::ifstream f(dir + "/state.dat");
    if (!f) return; // no save file yet

    std::string line;
    while (std::getline(f, line)) {
        if (line.empty()) continue;
        auto fs = splitFields(line);
        if (fs.empty()) continue;
        const std::string& type = fs[0];

        if (type == "USER" && fs.size() >= 3) {
            d.users.push_back({fs[1], fs[2], false});
            server_event_user_loaded(fs[1].c_str(), fs[2].c_str());

        } else if (type == "TEAM" && fs.size() >= 5) {
            d.teams.push_back({fs[1], fs[2], fs[3], fs[4]});

        } else if (type == "CHAN" && fs.size() >= 5) {
            d.channels.push_back({fs[1], fs[2], fs[3], fs[4]});

        } else if (type == "THRD" && fs.size() >= 7) {
            Thread t;
            t.uuid         = fs[1];
            t.channel_uuid = fs[2];
            t.creator_uuid = fs[3];
            t.timestamp    = static_cast<time_t>(std::stol(fs[4]));
            t.title        = fs[5];
            t.body         = fs[6];
            d.threads.push_back(std::move(t));

        } else if (type == "CMT" && fs.size() >= 6) {
            Comment c;
            c.uuid         = fs[1];
            c.thread_uuid  = fs[2];
            c.creator_uuid = fs[3];
            c.timestamp    = static_cast<time_t>(std::stol(fs[4]));
            c.body         = fs[5];
            d.comments.push_back(std::move(c));

        } else if (type == "SUB" && fs.size() >= 3) {
            d.subscriptions.push_back({fs[1], fs[2]});

        } else if (type == "DM" && fs.size() >= 6) {
            DirectMessage m;
            m.uuid          = fs[1];
            m.sender_uuid   = fs[2];
            m.receiver_uuid = fs[3];
            m.timestamp     = static_cast<time_t>(std::stol(fs[4]));
            m.body          = fs[5];
            d.messages.push_back(std::move(m));
        }
    }

    std::cout << "persist: loaded "
              << d.users.size()    << " users, "
              << d.teams.size()    << " teams, "
              << d.channels.size() << " channels, "
              << d.threads.size()  << " threads, "
              << d.comments.size() << " comments, "
              << d.subscriptions.size() << " subs, "
              << d.messages.size() << " DMs\n";
}
