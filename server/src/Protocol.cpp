#include "../include/Protocol.hpp"
#include <uuid/uuid.h>

namespace Protocol {

std::string newUuid() {
    uuid_t  id;
    char    buf[37];
    uuid_generate(id);
    uuid_unparse_lower(id, buf);
    return std::string(buf);
}

std::vector<std::string> parseLine(const std::string& raw) {
    std::vector<std::string> tokens;
    std::string line = raw;

    // Strip trailing CR/LF
    while (!line.empty() &&
           (line.back() == '\n' || line.back() == '\r'))
        line.pop_back();

    size_t i = 0;
    while (i < line.size()) {
        // Skip whitespace
        while (i < line.size() && line[i] == ' ') ++i;
        if (i >= line.size()) break;

        if (line[i] == '"') {
            // Quoted token — extract inner content
            ++i;
            size_t start = i;
            while (i < line.size() && line[i] != '"') ++i;
            tokens.push_back(line.substr(start, i - start));
            if (i < line.size()) ++i; // skip closing quote
        } else {
            // Unquoted token
            size_t start = i;
            while (i < line.size() && line[i] != ' ') ++i;
            tokens.push_back(line.substr(start, i - start));
        }
    }
    return tokens;
}

} // namespace Protocol
