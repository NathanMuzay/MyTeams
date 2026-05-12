#pragma once
#include <string>
#include <vector>
#include <sstream>

namespace Protocol {

// ── Opcodes: Client → Server ──────────────────────────────────────
constexpr int CMD_LOGIN       = 101;
constexpr int CMD_LOGOUT      = 102;
constexpr int CMD_USERS       = 103;
constexpr int CMD_USER        = 104;
constexpr int CMD_SEND        = 105;
constexpr int CMD_MESSAGES    = 106;
constexpr int CMD_SUBSCRIBE   = 107;
constexpr int CMD_SUBSCRIBED  = 108;
constexpr int CMD_UNSUBSCRIBE = 109;
constexpr int CMD_USE         = 110;
constexpr int CMD_CREATE      = 111;
constexpr int CMD_LIST        = 112;
constexpr int CMD_INFO        = 113;

// ── Response codes: Server → Client ──────────────────────────────
constexpr int RES_OK              = 200;
constexpr int RES_USER            = 201;  // list item
constexpr int RES_TEAM            = 202;  // list item
constexpr int RES_CHANNEL         = 203;  // list item
constexpr int RES_THREAD          = 204;  // list item
constexpr int RES_COMMENT         = 205;  // list item
constexpr int RES_MESSAGE         = 206;  // DM history item
constexpr int RES_USER_INFO       = 211;  // /info user
constexpr int RES_TEAM_INFO       = 212;  // /info team
constexpr int RES_CHANNEL_INFO    = 213;  // /info channel
constexpr int RES_THREAD_INFO     = 214;  // /info thread
constexpr int RES_TEAM_CREATED    = 221;  // /create team ok
constexpr int RES_CHANNEL_CREATED = 222;  // /create channel ok
constexpr int RES_THREAD_CREATED  = 223;  // /create thread ok
constexpr int RES_REPLY_CREATED   = 224;  // /create reply ok
constexpr int RES_SUBSCRIBED      = 225;  // /subscribe ok
constexpr int RES_UNSUBSCRIBED    = 226;  // /unsubscribe ok
constexpr int RES_ERROR           = 400;

// ── Push events ───────────────────────────────────────────────────
constexpr int EVT_LOGIN         = 301;
constexpr int EVT_LOGOUT        = 302;
constexpr int EVT_DM            = 303;
constexpr int EVT_TEAM_CREATED  = 304;
constexpr int EVT_CHAN_CREATED  = 307;
constexpr int EVT_THR_CREATED   = 308;
constexpr int EVT_REPLY_CREATED = 309;

// ── Error sub-codes ───────────────────────────────────────────────
constexpr int ERR_UNKNOWN_CMD        =  1;
constexpr int ERR_NOT_LOGGED_IN      =  2;
constexpr int ERR_ALREADY_LOGGED     =  3;
constexpr int ERR_USER_NOT_FOUND     =  4;
constexpr int ERR_TEAM_NOT_FOUND     =  5;
constexpr int ERR_CHANNEL_NOT_FOUND  =  6;
constexpr int ERR_THREAD_NOT_FOUND   =  7;
constexpr int ERR_ALREADY_SUBSCRIBED =  8;
constexpr int ERR_NOT_SUBSCRIBED     =  9;
constexpr int ERR_NAME_TOO_LONG      = 11;
constexpr int ERR_BAD_ARGS           = 12;
constexpr int ERR_ALREADY_EXISTS     = 13;

// ── UUID generator ────────────────────────────────────────────────
std::string newUuid();

// ── Line parser ───────────────────────────────────────────────────
std::vector<std::string> parseLine(const std::string& line);

// ── Msg: fluent line builder ──────────────────────────────────────
class Msg {
public:
    explicit Msg(int code) { _ss << code; }

    Msg& q(const std::string& s) {
        _ss << " \"" << s << '"';
        return *this;
    }
    Msg& n(long v) {
        _ss << ' ' << v;
        return *this;
    }
    std::string str() const { return _ss.str() + '\n'; }
    operator std::string() const { return str(); }

private:
    std::ostringstream _ss;
};

} // namespace Protocol
