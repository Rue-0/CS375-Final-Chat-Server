
#include "chat_server.h"

#include <iostream>

int main() {
    const int PORT = 9090;
    const size_t WORKER_THREADS = 4;

    ChatServer server(PORT, WORKER_THREADS);

    if (!server.start()) {
        std::cerr << "Failed to start chat server.\n";
        return 1;
    }

    std::cout << "Multi-Group Chat Server\n";
    std::cout << "Port: " << PORT << "\n";
    std::cout << "Worker threads: "
              << WORKER_THREADS << "\n";

    server.run();

    return 0;
}
