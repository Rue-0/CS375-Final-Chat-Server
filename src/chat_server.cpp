
#include "chat_server.h"

#include <arpa/inet.h>
#include <cerrno>
#include <csignal>
#include <ctime>
#include <iostream>
#include <mutex>
#include <netinet/in.h>
#include <poll.h>
#include <sstream>
#include <sys/socket.h>
#include <unistd.h>
#include <vector>

// Constructor
ChatServer::ChatServer(int port_number, size_t workers)
    : port(port_number), worker_pool(workers) {
}

// Destructor
ChatServer::~ChatServer() {
    stop();
}

// Start TCP server
bool ChatServer::start() {
    if (running) return true;

    std::signal(SIGPIPE, SIG_IGN);

    server_fd = socket(AF_INET, SOCK_STREAM, 0);

    if (server_fd < 0) {
        perror("Socket creation failed");
        return false;
    }

    int opt = 1;

    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR,
                   &opt, sizeof(opt)) < 0) {
        perror("setsockopt failed");
        stop();
        return false;
    }

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(port);

    if (bind(server_fd,
             reinterpret_cast<sockaddr*>(&address),
             sizeof(address)) < 0) {
        perror("Bind failed");
        stop();
        return false;
    }

    if (listen(server_fd, 20) < 0) {
        perror("Listen failed");
        stop();
        return false;
    }

    running = true;

    std::cout << "Chat server started on port "
              << port << std::endl;

    return true;
}

// Stop server
void ChatServer::stop() {
    running = false;

    if (server_fd >= 0) {
        close(server_fd);
        server_fd = -1;
    }

    std::unique_lock<std::shared_mutex> lock(clients_mutex);

    for (auto& entry : clients) {
        close(entry.first);
    }

    clients.clear();
    input_buffers.clear();
}

// Main I/O multiplexing loop
void ChatServer::run() {
    if (!running) {
        std::cerr << "Server is not running.\n";
        return;
    }

    std::cout << "Waiting for client connections...\n";

    while (running) {
        std::vector<pollfd> fds;

        pollfd listener{};
        listener.fd = server_fd;
        listener.events = POLLIN;
        fds.push_back(listener);

        {
            std::shared_lock<std::shared_mutex> lock(clients_mutex);

            for (const auto& entry : clients) {
                pollfd client{};
                client.fd = entry.first;
                client.events = POLLIN;
                fds.push_back(client);
            }
        }

        int ready = poll(fds.data(), fds.size(), 500);

        if (ready < 0) {
            if (errno == EINTR) continue;

            perror("poll failed");
            break;
        }

        if (ready == 0) continue;

        if (fds[0].revents & POLLIN) {
            accept_client();
        }

        for (size_t i = 1; i < fds.size(); ++i) {
            int fd = fds[i].fd;

            if (fds[i].revents & (POLLERR | POLLHUP | POLLNVAL)) {
                disconnect_client(fd);
                continue;
            }

            if (fds[i].revents & POLLIN) {
                handle_client_data(fd);
            }
        }
    }

    stop();
}

// Accept a new client
void ChatServer::accept_client() {
    sockaddr_in client_address{};
    socklen_t length = sizeof(client_address);

    int fd = accept(
        server_fd,
        reinterpret_cast<sockaddr*>(&client_address),
        &length
    );

    if (fd < 0) {
        perror("Accept failed");
        return;
    }

    int user_id = next_user_id++;

    ClientSession session{};
    session.socket_fd = fd;
    session.user_id = user_id;
    session.username = "User" + std::to_string(user_id);
    session.current_group = -1;

    {
        std::unique_lock<std::shared_mutex> lock(clients_mutex);
        clients[fd] = session;
        input_buffers[fd] = "";
    }

    std::cout << session.username
              << " connected." << std::endl;

    send_to_client(fd,
        "Welcome " + session.username +
        "!\nType /help for commands.\n");
}

// Receive incoming client data
void ChatServer::handle_client_data(int fd) {
    char buffer[2048];

    ssize_t bytes = recv(fd, buffer, sizeof(buffer), 0);

    if (bytes == 0) {
        disconnect_client(fd);
        return;
    }

    if (bytes < 0) {
        if (errno == EINTR || errno == EAGAIN) return;

        disconnect_client(fd);
        return;
    }

    std::string& pending = input_buffers[fd];
    pending.append(buffer, static_cast<size_t>(bytes));

    if (pending.size() > 8192) {
        send_to_client(fd, "ERROR: Input too large.\n");
        disconnect_client(fd);
        return;
    }

    size_t position;

    while ((position = pending.find('\n')) != std::string::npos) {
        std::string command = pending.substr(0, position);
        pending.erase(0, position + 1);

        if (!command.empty() && command.back() == '\r') {
            command.pop_back();
        }

        if (command.size() > 1024) {
            send_to_client(fd, "ERROR: Command too long.\n");
            continue;
        }

        if (!command.empty()) {
    dispatch_command(fd, command);
        }

        {
            std::shared_lock<std::shared_mutex> lock(clients_mutex);
            if (clients.find(fd) == clients.end()) return;
        }
    }
}

// Disconnect a client
void ChatServer::disconnect_client(int fd) {
    int user_id = -1;

    {
        std::unique_lock<std::shared_mutex> lock(clients_mutex);

        auto it = clients.find(fd);

        if (it == clients.end()) return;

        user_id = it->second.user_id;

        clients.erase(it);
        input_buffers.erase(fd);
    }

    {
        std::shared_lock<std::shared_mutex> lock(groups_mutex);

        for (auto& entry : groups) {
            std::unique_lock<std::shared_mutex> group_lock(
                entry.second->mutex
            );

            entry.second->members.erase(user_id);
        }
    }

    close(fd);

    std::cout << "User" << user_id
              << " disconnected." << std::endl;
}

// Create a chat group
int ChatServer::create_group(const std::string& name) {
    if (name.empty()) return -1;

    int id = next_group_id++;

    auto group = std::make_shared<ChatGroup>();
    group->id = id;
    group->name = name;

    {
        std::unique_lock<std::shared_mutex> lock(groups_mutex);
        groups[id] = group;
    }

    std::cout << "Group created: "
              << name << " (ID " << id << ")\n";

    return id;
}

// Join a chat group
bool ChatServer::join_group(int user_id, int group_id) {
    std::shared_ptr<ChatGroup> group;

    {
        std::shared_lock<std::shared_mutex> lock(groups_mutex);

        auto it = groups.find(group_id);

        if (it == groups.end()) return false;

        group = it->second;
    }

    int previous_group = -1;

    {
        std::shared_lock<std::shared_mutex> lock(clients_mutex);

        bool found = false;

        for (const auto& entry : clients) {
            if (entry.second.user_id == user_id) {
                previous_group = entry.second.current_group;
                found = true;
                break;
            }
        }

        if (!found) return false;
    }

    if (previous_group >= 0 && previous_group != group_id) {
        leave_group(user_id, previous_group);
    }

    {
        std::unique_lock<std::shared_mutex> lock(group->mutex);
        group->members.insert(user_id);
    }

    {
        std::unique_lock<std::shared_mutex> lock(clients_mutex);

        for (auto& entry : clients) {
            if (entry.second.user_id == user_id) {
                entry.second.current_group = group_id;
                break;
            }
        }
    }

    return true;
}

// Leave a chat group
bool ChatServer::leave_group(int user_id, int group_id) {
    std::shared_ptr<ChatGroup> group;

    {
        std::shared_lock<std::shared_mutex> lock(groups_mutex);

        auto it = groups.find(group_id);

        if (it == groups.end()) return false;

        group = it->second;
    }

    bool removed;

    {
        std::unique_lock<std::shared_mutex> lock(group->mutex);
        removed = group->members.erase(user_id) > 0;
    }

    {
        std::unique_lock<std::shared_mutex> lock(clients_mutex);

        for (auto& entry : clients) {
            if (entry.second.user_id == user_id &&
                entry.second.current_group == group_id) {
                entry.second.current_group = -1;
                break;
            }
        }
    }

    return removed;
}


void ChatServer::broadcast_message(
    int user_id,
    int group_id,
    const std::string& message
) {
    std::shared_ptr<ChatGroup> group;

    {
        std::shared_lock<std::shared_mutex> lock(groups_mutex);

        auto it = groups.find(group_id);

        if (it == groups.end()) return;

        group = it->second;
    }

    std::vector<int> members;

    ChatMessage chat_message{
        user_id, group_id, message, get_timestamp()
    };

    {
        std::unique_lock<std::shared_mutex> lock(group->mutex);

        if (group->members.count(user_id) == 0) return;

        group->history.push_back(chat_message);

        if (group->history.size() > MAX_HISTORY) {
            group->history.pop_front();
        }

        members.assign(group->members.begin(),
                       group->members.end());
    }

    std::string formatted =
        "[" + chat_message.timestamp + "] User" +
        std::to_string(user_id) + ": " + message + "\n";

    std::vector<int> recipients;

    {
        std::shared_lock<std::shared_mutex> lock(clients_mutex);

        for (const auto& entry : clients) {
            for (int member : members) {
                if (entry.second.user_id == member) {
                    recipients.push_back(entry.first);
                    break;
                }
            }
        }
    }

    for (int fd : recipients) {
        send_to_client(fd, formatted);
    }
}

// Retrieve recent group messages
std::vector<ChatMessage> ChatServer::get_history(int group_id) {
    std::shared_ptr<ChatGroup> group;

    {
        std::shared_lock<std::shared_mutex> lock(groups_mutex);

        auto it = groups.find(group_id);

        if (it == groups.end()) return {};

        group = it->second;
    }

    std::shared_lock<std::shared_mutex> lock(group->mutex);

    return std::vector<ChatMessage>(
        group->history.begin(),
        group->history.end()
    );
}

// Process text-based chat commands
void ChatServer::process_command(
    int fd,
    const std::string& command
) {
    int user_id;
    int current_group;

    {
        std::shared_lock<std::shared_mutex> lock(clients_mutex);

        auto it = clients.find(fd);
        if (it == clients.end()) return;

        user_id = it->second.user_id;
        current_group = it->second.current_group;
    }

    if (command == "/help") {
        send_to_client(fd,
            "Commands:\n"
            "/create GROUP_NAME\n"
            "/groups\n"
            "/join GROUP_ID\n"
            "/leave\n"
            "/history\n"
            "/help\n"
            "Type normal text to chat.\n"
        );
    }
    else if (command.rfind("/create ", 0) == 0) {
        std::string name = command.substr(8);

        int id = create_group(name);

        if (id < 0) {
            send_to_client(fd, "Invalid group name.\n");
        } else {
            send_to_client(fd,
                "Created group ID: " +
                std::to_string(id) + "\n");
        }
    }
    else if (command == "/groups") {
        std::string response = "Available groups:\n";

        {
            std::shared_lock<std::shared_mutex> lock(groups_mutex);

            for (const auto& entry : groups) {
                response += std::to_string(entry.first) +
                    " - " + entry.second->name + "\n";
            }
        }

        send_to_client(fd, response);
    }
    else if (command.rfind("/join ", 0) == 0) {
        try {
            size_t used = 0;
            int id = std::stoi(command.substr(6), &used);

            if (used != command.size() - 6) {
                throw std::invalid_argument("Invalid group ID");
            }

            if (join_group(user_id, id)) {
                send_to_client(fd,
                    "Joined group " +
                    std::to_string(id) + "\n");

                auto history = get_history(id);

                for (const auto& msg : history) {
                    send_to_client(fd,
                        "[" + msg.timestamp + "] User" +
                        std::to_string(msg.sender_id) +
                        ": " + msg.text + "\n");
                }
            } else {
                send_to_client(fd, "Group not found.\n");
            }
        }
        catch (const std::exception&) {
            send_to_client(fd, "Invalid group ID.\n");
        }
    }
    else if (command == "/leave") {
        if (current_group < 0) {
            send_to_client(fd, "Not in a group.\n");
        }
        else if (leave_group(user_id, current_group)) {
            send_to_client(fd, "Left group.\n");
        }
    }
    else if (command == "/history") {
        if (current_group < 0) {
            send_to_client(fd, "Join a group first.\n");
            return;
        }

        auto history = get_history(current_group);

        for (const auto& msg : history) {
            send_to_client(fd,
                "[" + msg.timestamp + "] User" +
                std::to_string(msg.sender_id) +
                ": " + msg.text + "\n");
        }

        if (history.empty()) {
            send_to_client(fd, "No message history.\n");
        }
    }
    else if (!command.empty() && command[0] == '/') {
        send_to_client(fd, "Unknown command.\n");
    }
    else {
        if (current_group < 0) {
            send_to_client(fd,
                "Join or create a group first.\n");
        } else {
            broadcast_message(user_id, current_group, command);
        }
    }
}

// Send data to a client
void ChatServer::send_to_client(
    int fd,
    const std::string& message
) {
    size_t sent_total = 0;

    while (sent_total < message.size()) {
        ssize_t sent = send(
            fd,
            message.data() + sent_total,
            message.size() - sent_total,
            MSG_NOSIGNAL
        );

        if (sent < 0 && errno == EINTR) continue;

        if (sent <= 0) return;

        sent_total += static_cast<size_t>(sent);
    }
}

// Generate message timestamp
std::string ChatServer::get_timestamp() {
    std::time_t now = std::time(nullptr);
    std::tm time_info{};

    localtime_r(&now, &time_info);

    char buffer[32];
    std::strftime(
        buffer,
        sizeof(buffer),
        "%H:%M:%S",
        &time_info
    );

    return std::string(buffer);
}



void ChatServer::dispatch_command(
    int fd, const std::string& command
) {
    int user_id;

    {
        std::unique_lock<std::shared_mutex> lock(clients_mutex);
        auto it = clients.find(fd);
        if (it == clients.end()) return;

        auto& session = it->second;

        if (session.pending_commands.size() >= 100) return;

        session.pending_commands.push_back(command);

        if (session.processing) return;

        session.processing = true;
        user_id = session.user_id;
    }

    worker_pool.enqueue([this, fd, user_id]() {
        while (true) {
            std::string command;

            {
                std::unique_lock<std::shared_mutex> lock(clients_mutex);
                auto it = clients.find(fd);

                if (it == clients.end() ||
                    it->second.user_id != user_id) return;

                auto& session = it->second;

                if (session.pending_commands.empty()) {
                    session.processing = false;
                    return;
                }

                command = std::move(session.pending_commands.front());
                session.pending_commands.pop_front();
            }

            process_command(fd, command);
        }
    });
}
