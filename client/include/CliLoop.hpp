#pragma once
#include "CliState.hpp"
#include <string>
#include <vector>

// Connect TCP socket; returns fd or throws
int cliConnect(const char* ip, int port);

// Main poll loop: stdin + socket
void cliRun(CliState& state);

// Send a formatted protocol message to the server
void cliSend(CliState& state, const std::string& msg);

// Handle a line received from the server
void cliHandleServerLine(CliState& state, const std::string& line);

// Handle a line typed by the user on stdin
void cliHandleInput(CliState& state, const std::string& line);

// Print help
void cliPrintHelp();
