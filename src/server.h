#pragma once
#include <string>

// Serves webDir over HTTP on localhost:port and exposes the engine as a JSON API.
int runServer(int port, const std::string& webDir);
