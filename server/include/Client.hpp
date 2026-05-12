#pragma once
#include "DataTypes.hpp"
#include <string>
#include <vector>

class Client {
public:
    explicit Client(int fd);
    ~Client();

    // Non-copyable, movable
    Client(const Client&)            = delete;
    Client& operator=(const Client&) = delete;
    Client(Client&&)                 = default;
    Client& operator=(Client&&)      = default;

    // ── Identity ────────────────────────────────────────────────
    int                fd()         const { return _fd; }
    const std::string& connUuid()   const { return _conn_uuid; }
    const std::string& userUuid()   const { return _user_uuid; }
    bool               isLoggedIn() const { return _logged_in; }

    void login(const std::string& user_uuid) {
        _user_uuid = user_uuid;
        _logged_in = true;
    }
    void logout() { _logged_in = false; }

    // ── Context ─────────────────────────────────────────────────
    Context&       ctx()       { return _ctx; }
    const Context& ctx() const { return _ctx; }

    // ── Read buffer ─────────────────────────────────────────────
    // Append raw received bytes
    void appendRead(const char* data, size_t n);
    // Extract and return all complete '\n'-terminated lines
    std::vector<std::string> drainLines();

    // ── Write buffer ────────────────────────────────────────────
    // Queue a message for sending
    void send(const std::string& msg);
    // True if there is data waiting to be sent
    bool hasPendingWrite() const;
    // Pointer + size for the next ::send() call
    const char* writeData()   const;
    size_t      writeSize()   const;
    // Consume n bytes from the front of the write buffer
    void        consumeWrite(size_t n);

private:
    int         _fd;
    std::string _conn_uuid;
    std::string _user_uuid;
    bool        _logged_in = false;
    Context     _ctx;

    // Read buffer: raw bytes appended, lines extracted
    std::string _rbuf;

    // Write buffer: data + read offset (avoids O(n) erase)
    std::string _wbuf;
    size_t      _woff = 0;
};
