#include "../include/CliState.hpp"

// ── Generic line drainer ──────────────────────────────────────────

std::vector<std::string> CliState::drainLines(std::string& buf) {
    std::vector<std::string> lines;
    size_t pos = 0;

    while (true) {
        size_t nl = buf.find('\n', pos);
        if (nl == std::string::npos) break;
        std::string line = buf.substr(pos, nl - pos);
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        lines.push_back(std::move(line));
        pos = nl + 1;
    }
    buf.erase(0, pos);
    return lines;
}

std::vector<std::string> CliState::drainSocketLines() {
    return drainLines(_rbuf);
}

std::vector<std::string> CliState::drainStdinLines() {
    return drainLines(_ibuf);
}

// ── Write buffer ──────────────────────────────────────────────────

void CliState::queueSend(const std::string& msg) {
    _wbuf += msg;
}

bool CliState::hasPendingWrite() const {
    return _woff < _wbuf.size();
}

const char* CliState::writeData() const {
    return _wbuf.data() + _woff;
}

size_t CliState::writeSize() const {
    return _wbuf.size() - _woff;
}

void CliState::consumeWrite(size_t n) {
    _woff += n;
    if (_woff >= _wbuf.size()) {
        _wbuf.clear();
        _woff = 0;
    } else if (_woff > _wbuf.size() / 2) {
        _wbuf.erase(0, _woff);
        _woff = 0;
    }
}
