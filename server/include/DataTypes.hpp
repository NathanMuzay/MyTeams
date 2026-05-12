#pragma once
#include <string>
#include <ctime>

static constexpr size_t MAX_NAME_LEN = 32;
static constexpr size_t MAX_DESC_LEN = 255;
static constexpr size_t MAX_BODY_LEN = 512;

struct User {
    std::string uuid;
    std::string name;
    bool        is_logged_in = false;
};

struct Team {
    std::string uuid;
    std::string creator_uuid;
    std::string name;
    std::string description;
};

struct Channel {
    std::string uuid;
    std::string team_uuid;
    std::string name;
    std::string description;
};

struct Thread {
    std::string uuid;
    std::string channel_uuid;
    std::string creator_uuid;
    std::string title;
    std::string body;
    time_t      timestamp = 0;
};

struct Comment {
    std::string uuid;
    std::string thread_uuid;
    std::string creator_uuid;
    std::string body;
    time_t      timestamp = 0;
};

struct DirectMessage {
    std::string uuid;
    std::string sender_uuid;
    std::string receiver_uuid;
    std::string body;
    time_t      timestamp = 0;
};

struct Subscription {
    std::string user_uuid;
    std::string team_uuid;
};

struct Context {
    std::string team_uuid;
    std::string channel_uuid;
    std::string thread_uuid;
    bool        has_team    = false;
    bool        has_channel = false;
    bool        has_thread  = false;

    void clear() { *this = Context{}; }
};
