#include "../include/Client.hpp"
#include "../include/Protocol.hpp"

Client::Client(int fd)
    : _fd(fd)
    , _conn_uuid(Protocol::newUuid())
    , _logged_in(false)
    , _woff(0)
{}

Client::~Client() = default;

// ── Read buffer ───────────────────────────────────────────────────

void Client::appendRead(const char* data, size_t n) {
    _rbuf.append(data, n);
}

std::vector<std::string> Client::drainLines() {
    std::vector<std::string> lines;
    size_t pos = 0;

    while (true) {
        size_t nl = _rbuf.find('\n', pos);
        if (nl == std::string::npos) break;

        std::string line = _rbuf.substr(pos, nl - pos);
        // Strip \r
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        lines.push_back(std::move(line));
        pos = nl + 1;
    }

    _rbuf.erase(0, pos);
    return lines;
}

// ── Write buffer ──────────────────────────────────────────────────

void Client::send(const std::string& msg) {
    _wbuf += msg;
}

bool Client::hasPendingWrite() const {
    return _woff < _wbuf.size();
}

const char* Client::writeData() const {
    return _wbuf.data() + _woff;
}

size_t Client::writeSize() const {
    return _wbuf.size() - _woff;
}

void Client::consumeWrite(size_t n) {
    _woff += n;
    // Compact the buffer once we've consumed past halfway
    if (_woff >= _wbuf.size()) {
        _wbuf.clear();
        _woff = 0;
    } else if (_woff > _wbuf.size() / 2) {
        _wbuf.erase(0, _woff);
        _woff = 0;
    }
}
