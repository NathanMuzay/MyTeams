#pragma once
#include "DataTypes.hpp"
#include <vector>
#include <string>
#include <algorithm>

class DataStore {
public:
    // ── Users ───────────────────────────────────────────────────
    User*  findUserByUuid(const std::string& uuid);
    User*  findUserByName(const std::string& name);
    User&  addUser(const std::string& uuid, const std::string& name);

    // ── Teams ───────────────────────────────────────────────────
    Team*  findTeam(const std::string& uuid);
    Team&  addTeam(const std::string& uuid, const std::string& creator,
                   const std::string& name, const std::string& desc);

    // ── Channels ────────────────────────────────────────────────
    Channel*  findChannel(const std::string& uuid);
    Channel&  addChannel(const std::string& uuid, const std::string& team_uuid,
                         const std::string& name, const std::string& desc);

    // ── Threads ─────────────────────────────────────────────────
    Thread*  findThread(const std::string& uuid);
    Thread&  addThread(const std::string& uuid, const std::string& channel_uuid,
                       const std::string& creator, const std::string& title,
                       const std::string& body, time_t ts);

    // ── Comments ────────────────────────────────────────────────
    Comment& addComment(const std::string& uuid, const std::string& thread_uuid,
                        const std::string& creator, const std::string& body,
                        time_t ts);

    // ── Subscriptions ───────────────────────────────────────────
    bool  isSubscribed(const std::string& user_uuid,
                       const std::string& team_uuid) const;
    void  addSub(const std::string& user_uuid, const std::string& team_uuid);
    void  removeSub(const std::string& user_uuid, const std::string& team_uuid);

    // ── Direct messages ─────────────────────────────────────────
    DirectMessage& addMessage(const std::string& uuid,
                              const std::string& sender,
                              const std::string& receiver,
                              const std::string& body, time_t ts);

    // ── Public collections (for iteration in commands) ───────────
    std::vector<User>          users;
    std::vector<Team>          teams;
    std::vector<Channel>       channels;
    std::vector<Thread>        threads;
    std::vector<Comment>       comments;
    std::vector<Subscription>  subscriptions;
    std::vector<DirectMessage> messages;

private:
    template<typename T>
    static T* findBy(std::vector<T>& vec,
                     std::string T::* field, const std::string& val) {
        auto it = std::find_if(vec.begin(), vec.end(),
            [&](const T& x){ return x.*field == val; });
        return it == vec.end() ? nullptr : &*it;
    }
};
