#pragma once
#include <string>
#include <vector>

struct CliContext {
    std::string team_uuid;
    std::string channel_uuid;
    std::string thread_uuid;
    bool has_team    = false;
    bool has_channel = false;
    bool has_thread  = false;

    void clear() { *this = CliContext{}; }
};

class CliState {
public:
    CliState() = default;

    // ── Connection ─────────────────────────────────────────────
    int         sockFd()      const { return _sock_fd; }
    void        setSockFd(int fd)   { _sock_fd = fd; }

    bool        running()     const { return _running; }
    void        stop()              { _running = false; }

    // ── Identity ───────────────────────────────────────────────
    const std::string& myUuid()     const { return _my_uuid; }
    void setMyUuid(const std::string& u)  { _my_uuid = u; }

    // ── Context ────────────────────────────────────────────────
    CliContext&       ctx()       { return _ctx; }
    const CliContext& ctx() const { return _ctx; }

    // ── Read buffer (socket) ──────────────────────────────────
    void appendSocketRead(const char* data, size_t n) {
        _rbuf.append(data, n);
    }
    std::vector<std::string> drainSocketLines();

    // ── Read buffer (stdin) ───────────────────────────────────
    void appendStdinRead(const char* data, size_t n) {
        _ibuf.append(data, n);
    }
    std::vector<std::string> drainStdinLines();

    // ── Write buffer (socket) ─────────────────────────────────
    void        queueSend(const std::string& msg);
    bool        hasPendingWrite()  const;
    const char* writeData()        const;
    size_t      writeSize()        const;
    void        consumeWrite(size_t n);

private:
    int         _sock_fd = -1;
    bool        _running = true;
    std::string _my_uuid;
    CliContext  _ctx;

    std::string _rbuf;
    std::string _ibuf;
    std::string _wbuf;
    size_t      _woff = 0;

    static std::vector<std::string> drainLines(std::string& buf);
};
