#include "../include/CliLoop.hpp"
#include <iostream>
#include <stdexcept>
#include <cstdlib>

int main(int argc, char** argv)
{
    if (argc == 2 && argv[1][0] == '-') {
        std::cout << "USAGE: ./myteams_cli ip port\n\n"
                  << "  ip    server IP address\n"
                  << "  port  server port number\n";
        return 0;
    }
    if (argc != 3) {
        std::cout << "USAGE: ./myteams_cli ip port\n";
        return 84;
    }

    int port = std::atoi(argv[2]);
    if (port <= 0 || port > 65535) {
        std::cout << "Invalid port: " << argv[2] << '\n';
        return 84;
    }

    try {
        CliState state;
        state.setSockFd(cliConnect(argv[1], port));
        std::cout << "Connected to " << argv[1] << ':' << port << '\n';
        std::cout << "Type /help for available commands.\n";
        cliRun(state);
    } catch (const std::exception& e) {
        std::cout << "Error: " << e.what() << '\n';
        return 84;
    }
    return 0;
}
