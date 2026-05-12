#pragma once
#include "DataStore.hpp"
#include <string>

class Persistence {
public:
    static void save(const DataStore& data,
                     const std::string& dir = "./save");
    static void load(DataStore& data,
                     const std::string& dir = "./save");

private:
    // Text serialization helpers
    static std::string   escape(const std::string& s);
    static std::string   unescape(const std::string& s);
    static std::vector<std::string> splitFields(const std::string& line);
};
