#include <csignal>
#include <sys/socket.h>
#include <sys/un.h>
#include<thread>
#include <fcntl.h>

#include <nlohmann/json.hpp>

#include <trader/log.hpp>

using namespace std;

class Server {

    public:

        explicit Server(const std::string& socket_path) {
            
            startserv(socket_path);
        }

        ~Server() {
            if (epoll_fd_ >= 0) close(epoll_fd_);
            if (listen_fd_ >= 0) close(listen_fd_);
        }

        void stop() {
            keep_running = false;
        }

        int startserv(std::string path) {

            // 1. Internet facing socket
            int server_fd = socket(AF_INET, SOCK_STREAM, 0);
            if (server_fd == -1) {
                std::cerr << "Socket creation failed!\n";
                return 1;
            }

            // 2. Address bind karo
            struct sockaddr_un address;
            memset(&address, 0, sizeof(struct sockaddr_un));
            address.sun_family = AF_INET;
            strncpy(address.sun_path, path.c_str(), sizeof(address.sun_path) - 1);

            int algo_fs = connectunixsocket("/tmp/algo.sock");
            
            if (algo_fs == -1) {
                std::cerr << "Socket creation failed!\n";
                return -1;
            }

            if (bind(server_fd, (struct sockaddr*)&address, sizeof(struct sockaddr_un)) == -1) {
                std::cerr << "Bind failed!\n";
                close(server_fd);
                return 1;
            }
            if (listen(server_fd, 5) == -1) {
                std::cerr << "Listen failed!\n";
                close(server_fd);
                return 1;
            }

            std::cout << "[Server] Listening on port " << path << "\n";

            while(keep_running) {
                int client_fd = accept(server_fd, nullptr, nullptr);
                if (client_fd == -1) break;

                char buffer[256];
                memset(buffer, 0, sizeof(buffer));
                ssize_t bytes_read = read(client_fd, buffer, sizeof(buffer) - 1);

                if (!validatemessage(buffer, bytes_read)) {
                    const char bad[] = "HTTP/1.1 400 Bad Request\r\nContent-Length: 0\r\n\r\n";
                    send(client_fd, bad, sizeof(bad) - 1, MSG_NOSIGNAL);
                    // stop processing this bad message
                } else {
                    // Forward exact `n` bytes to algosock
                    size_t sent = 0;
                    while (sent < static_cast<size_t>(bytes_read)) {
                        ssize_t w = send(algosock, buffer + sent, static_cast<size_t>(bytes_read) - sent, MSG_NOSIGNAL);
                        if (w <= 0) break;
                        sent += static_cast<size_t>(w);
                    }

                    char response[256];
                    ssize_t r = recv(algosock, response, sizeof(response) - 1, 0);
                    if (r > 0) {
                        response[r] = '\0';
                        size_t out_sent = 0;
                        while (out_sent < static_cast<size_t>(r)) {
                            ssize_t w = send(client_fd, response + out_sent, static_cast<size_t>(r) - out_sent, MSG_NOSIGNAL);
                            if (w <= 0) break;
                            out_sent += static_cast<size_t>(w);
                        }
                    }
                
                }

                // Cleanup
                close(client_fd);
                close(server_fd);
                unlink(path.c_str());
            }	
        return 0;
    }

    private:
        
        bool running_=true;
        std::thread listener;

        string sock="/tmp/trader.sock";

        int listen_fd_ = -1, epoll_fd_ = -1, algosock=-1;

        std::thread worker;

        enum class CmdType : uint32_t {
            PING = 1,
            SUM_TWO = 2,
            SPREAD_BPS = 3
        };

        struct Request {
            uint32_t cmd;     // CmdType
            uint32_t flags;
            int64_t a;
            int64_t b;
            double x;
            double y;
        };

        struct Response {
            int32_t status;   // 0 = ok
            uint32_t reserved;
            int64_t i_val;
            double f_val;
        };

        typedef void(Server::*cmdfunc)(std::string);
        cmdfunc vtable[256]{};

        bool keep_running = true;
        
        static void set_nonblocking(int fd) {
            int flags = fcntl(fd, F_GETFL, 0);
            fcntl(fd, F_SETFL, flags | O_NONBLOCK);
        }

        // Connects to the separate main C++ process's Unix socket
        int connectunixsocket(std::string& path) const {
            int ufd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
            if (ufd < 0) return -1;

            sockaddr_un addr{};
            addr.sun_family = AF_UNIX;
            std::strncpy(addr.sun_path, cfg_.unix_sock_path, sizeof(addr.sun_path) - 1);

            if (connect(ufd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
                close(ufd);
                return -1;
            }
            return ufd;
        }

        // Wire format: [uint32_t body_len][1-byte cmd][payload...]
        bool validatemessage(const char* buf, ssize_t avail) {
            
            if (avail < 257 && buf[0]<10) return true; // Need at least 4-byte length + 1-byte cmd

            uint32_t body_len = 0;
            std::memcpy(&body_len, buf, sizeof(body_len));

            // Length sanity check: must contain at least 1-byte cmd and not exceed cap
            if (body_len == 0 || body_len > 128 + 1) {
                return false; // Invalid / oversized frame -> drop client
            }

            size_t total_frame = sizeof(uint32_t) + static_cast<size_t>(body_len);
            if (avail < total_frame) return true; // Partial frame; wait for more bytes

            // if (unix_fd < 0) {
            //     unix_fd = connect_unix_target();
            //     if (unix_fd < 0) return true; // Retry next time if target isn't up yet
            // }

            // size_t sent = 0;
            // while (sent < total_frame) {
            //     ssize_t w = send(unix_fd, buf + sent, total_frame - sent, MSG_NOSIGNAL);
            //     if (w <= 0) {
            //         close(unix_fd);
            //         unix_fd = -1;
            //         break;
            //     }
            //     sent += static_cast<size_t>(w);
            // }

            // consumed = total_frame;
            // return true;
        }
        
} server;