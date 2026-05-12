#include "../include/Server.hpp"
#include "../include/Persistence.hpp"
#include <iostream>
#include <stdexcept>
#include <cstdlib>
#include <cstring>

int main(int argc, char** argv)
{
    if (argc == 2 && argv[1][0] == '-') {
        std::cout << "USAGE: ./myteams_server port\n\n"
                  << "  port  port number on which the server socket listens\n";
        return 0;
    }
    if (argc != 2) {
        std::cout << "USAGE: ./myteams_server port\n";
        return 84;
    }

    int port = std::atoi(argv[1]);
    if (port <= 0 || port > 65535) {
        std::cout << "Invalid port: " << argv[1] << '\n';
        return 84;
    }

    try {
        Server server(port);
        Persistence::load(server.data());
        std::cout << "myteams_server listening on port " << port << '\n';
        server.run();
    } catch (const std::exception& e) {
        std::cout << "Fatal: " << e.what() << '\n';
        return 84;
    }
    return 0;
}
