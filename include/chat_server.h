
#pragma once

#include "thread_pool.h"

#include <atomic>
#include <deque>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

struct ChatMessage {
    int sender_id;
    int group_id;
    std::string text;
    std::string timestamp;
};

struct ChatGroup {
    int id;
    std::string name;
    std::unordered_set<int> members;
    std::deque<ChatMessage> history;
    mutable std::shared_mutex mutex;
};


struct ClientSession {
    int socket_fd;
    int user_id;
    std::string username;
    int current_group = -1;

    // Prevent multiple workers from processing
    // commands for this client simultaneously.
    bool processing = false;

    // Commands awaiting execution, in arrival order.
    std::deque<std::string> pending_commands;
};


class ChatServer {
private:
    int server_fd = -1;
    int port;

    std::atomic<bool> running{false};
    std::atomic<int> next_group_id{1};
    std::atomic<int> next_user_id{1};

    ThreadPool worker_pool;

    std::unordered_map<int, std::shared_ptr<ChatGroup>> groups;
    std::unordered_map<int, ClientSession> clients;
    std::unordered_map<int, std::string> input_buffers;

    mutable std::shared_mutex groups_mutex;
    mutable std::shared_mutex clients_mutex;

    static constexpr size_t MAX_HISTORY = 50;

public:
    explicit ChatServer(int port_number, size_t workers = 4);

    ~ChatServer();

    bool start();

    void stop();

    void run();

    int create_group(const std::string& name);

    bool join_group(int user_id, int group_id);

    bool leave_group(int user_id, int group_id);

    void broadcast_message(
        int user_id,
        int group_id,
        const std::string& message
    );

    std::vector<ChatMessage> get_history(int group_id);

private:
    void accept_client();

    void handle_client_data(int client_fd);

    void disconnect_client(int client_fd);

    void process_command(
        int client_fd,
        const std::string& command
    );


    void dispatch_command(
    int client_fd,
    const std::string& command
    );


    void send_to_client(
        int client_fd,
        const std::string& message
    );

    std::string get_timestamp();
};
