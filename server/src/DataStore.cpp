#include "../include/DataStore.hpp"
#include <algorithm>

// ── Users ─────────────────────────────────────────────────────────

User* DataStore::findUserByUuid(const std::string& uuid) {
    return findBy(users, &User::uuid, uuid);
}

User* DataStore::findUserByName(const std::string& name) {
    return findBy(users, &User::name, name);
}

User& DataStore::addUser(const std::string& uuid, const std::string& name) {
    users.push_back({uuid, name, false});
    return users.back();
}

// ── Teams ─────────────────────────────────────────────────────────

Team* DataStore::findTeam(const std::string& uuid) {
    return findBy(teams, &Team::uuid, uuid);
}

Team& DataStore::addTeam(const std::string& uuid,
    const std::string& creator,
    const std::string& name,
    const std::string& desc)
{
    teams.push_back({uuid, creator, name, desc});
    return teams.back();
}

// ── Channels ──────────────────────────────────────────────────────

Channel* DataStore::findChannel(const std::string& uuid) {
    return findBy(channels, &Channel::uuid, uuid);
}

Channel& DataStore::addChannel(const std::string& uuid,
    const std::string& team_uuid,
    const std::string& name,
    const std::string& desc)
{
    channels.push_back({uuid, team_uuid, name, desc});
    return channels.back();
}

// ── Threads ───────────────────────────────────────────────────────

Thread* DataStore::findThread(const std::string& uuid) {
    return findBy(threads, &Thread::uuid, uuid);
}

Thread& DataStore::addThread(const std::string& uuid,
    const std::string& channel_uuid,
    const std::string& creator,
    const std::string& title,
    const std::string& body,
    time_t ts)
{
    threads.push_back({uuid, channel_uuid, creator, title, body, ts});
    return threads.back();
}

// ── Comments ──────────────────────────────────────────────────────

Comment& DataStore::addComment(const std::string& uuid,
    const std::string& thread_uuid,
    const std::string& creator,
    const std::string& body,
    time_t ts)
{
    comments.push_back({uuid, thread_uuid, creator, body, ts});
    return comments.back();
}

// ── Subscriptions ─────────────────────────────────────────────────

bool DataStore::isSubscribed(const std::string& user_uuid,
    const std::string& team_uuid) const
{
    return std::any_of(subscriptions.begin(), subscriptions.end(),
        [&](const Subscription& s){
            return s.user_uuid == user_uuid && s.team_uuid == team_uuid;
        });
}

void DataStore::addSub(const std::string& user_uuid,
    const std::string& team_uuid)
{
    subscriptions.push_back({user_uuid, team_uuid});
}

void DataStore::removeSub(const std::string& user_uuid,
    const std::string& team_uuid)
{
    auto it = std::find_if(subscriptions.begin(), subscriptions.end(),
        [&](const Subscription& s){
            return s.user_uuid == user_uuid && s.team_uuid == team_uuid;
        });
    if (it != subscriptions.end())
        subscriptions.erase(it);
}

// ── Direct messages ───────────────────────────────────────────────

DirectMessage& DataStore::addMessage(const std::string& uuid,
    const std::string& sender,
    const std::string& receiver,
    const std::string& body,
    time_t ts)
{
    messages.push_back({uuid, sender, receiver, body, ts});
    return messages.back();
}
