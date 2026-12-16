
#include <iostream>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <unordered_map>
#include <sstream>
#include <vector>
#include <string>
#include <fstream>
#include <mutex>

#include "parser.h"
#include "lru.h"
#include "threadpool.h"

int main() {

    int server_fd = socket(AF_INET, SOCK_STREAM, 0);

    if (server_fd == -1) {
        std::cout << "Socket failed\n";
        return 1;
    }

    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    std::cout << "Socket created: " << server_fd << "\n";

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(6379);
    addr.sin_addr.s_addr = INADDR_ANY;

    if (bind(server_fd, (sockaddr*)&addr, sizeof(addr)) == -1) {
        std::cout << "Bind failed\n";
        close(server_fd);
        return 1;
    }

    std::cout << "Bound to port 6379\n";

    if (listen(server_fd, 5) == -1) {
        std::cout << "Listen failed\n";
        close(server_fd);
        return 1;
    }

    std::cout << "Listening to port 6379\n";
    std::cout << "Waiting for clients...\n";

    // Shared data structures
    std::mutex store_mutex;
    std::mutex wal_mutex;

    LRUStore store(1000);

    // Open WAL file
    std::ofstream wal("wal.log", std::ios::app);

    if (!wal.is_open()) {
        std::cout << "Failed to open WAL file\n";
        close(server_fd);
        return 1;
    }

    // WAL Recovery
    std::ifstream log("wal.log");
    std::string entry;

    while (std::getline(log, entry)) {

        std::stringstream ss(entry);
        std::string cmd;

        ss >> cmd;

        if (cmd == "SET") {

            std::string key, value;
            ss >> key >> value;

            store.set(key, value);
        }

        else if (cmd == "DEL") {

            std::string key;
            ss >> key;

            store.del(key);
        }

        else if (cmd == "EXPIRE") {

            std::string key;
            int seconds;

            ss >> key >> seconds;

            store.expire(key, seconds);
        }
    }

    log.close();

    std::cout << "WAL replayed\n";

    // Create thread pool
    ThreadPool pool(4);

    // Accept clients
    while (true) {

        int client_fd = accept(server_fd, nullptr, nullptr);

        if (client_fd == -1) {
            std::cout << "Accept failed\n";
            continue;
        }

        std::cout << "Client connected! FD: " << client_fd << "\n";

        pool.enqueue([client_fd, &store, &wal, &store_mutex, &wal_mutex]() {

            while (true) {

                char buffer[1024] = {};

                int bytes = recv(client_fd, buffer, sizeof(buffer), 0);

                if (bytes <= 0) {
                    std::cout << "Client disconnected\n";
                    break;
                }

                std::cout << "Received " << bytes
                          << " bytes: " << buffer << "\n";

                std::vector<std::string> cmd =
                    parse_resp(std::string(buffer, bytes));

                std::string response;

                if (cmd.empty()) {
                    response = "-ERR empty command\r\n";
                }

                else if (cmd[0] == "PING") {
                    response = "+PONG\r\n";
                }

                else if (cmd[0] == "SET" && cmd.size() >= 3) {

                    {
                        std::lock_guard<std::mutex> lock(store_mutex);
                        store.set(cmd[1], cmd[2]);
                    }

                    {
                        std::lock_guard<std::mutex> lock(wal_mutex);

                        wal << "SET " << cmd[1] << " "
                            << cmd[2] << "\n";

                        wal.flush();
                    }

                    response = "+OK\r\n";
                }

                else if (cmd[0] == "GET" && cmd.size() >= 2) {

                    std::string val;

                    {
                        std::lock_guard<std::mutex> lock(store_mutex);
                        val = store.get(cmd[1]);
                    }

                    if (val != "") {
                        response = "$" + std::to_string(val.size())
                                   + "\r\n" + val + "\r\n";
                    }
                    else {
                        response = "$-1\r\n";
                    }
                }

                else if (cmd[0] == "DEL" && cmd.size() >= 2) {

                    {
                        std::lock_guard<std::mutex> lock(store_mutex);
                        store.del(cmd[1]);
                    }

                    {
                        std::lock_guard<std::mutex> lock(wal_mutex);

                        wal << "DEL " << cmd[1] << "\n";
                        wal.flush();
                    }

                    response = "+OK\r\n";
                }

                else if (cmd[0] == "EXISTS" && cmd.size() >= 2) {

                    bool exists;

                    {
                        std::lock_guard<std::mutex> lock(store_mutex);
                        exists = store.exists(cmd[1]);
                    }

                    response = exists ? ":1\r\n" : ":0\r\n";
                }

                else if (cmd[0] == "EXPIRE" && cmd.size() >= 3) {

                    int seconds = std::stoi(cmd[2]);

                    {
                        std::lock_guard<std::mutex> lock(store_mutex);
                        store.expire(cmd[1], seconds);
                    }

                    {
                        std::lock_guard<std::mutex> lock(wal_mutex);

                        wal << "EXPIRE " << cmd[1] << " "
                            << cmd[2] << "\n";

                        wal.flush();
                    }

                    response = ":1\r\n";
                }

                else if (cmd[0] == "TTL" && cmd.size() >= 2) {

                    int ttl;

                    {
                        std::lock_guard<std::mutex> lock(store_mutex);
                        ttl = store.ttl(cmd[1]);
                    }

                    response = ":" + std::to_string(ttl) + "\r\n";
                }

                else {
                    response = "-ERR unknown command\r\n";
                }

                send(client_fd, response.c_str(), response.size(), 0);

            } // End receive loop

            close(client_fd);

        }); // End pool.enqueue()

    } // End accept loop

    close(server_fd);

    return 0;
}
