#include <csignal>
#include <sys/socket.h>
#include <sys/un.h>

#include <nlohmann/json.hpp>

#include <trader/log.hpp>
#include <trader/config.hpp>

using namespace std;

class Server {

    public:

        explicit Server(const std::string& socket_path) {
            
            start_serv();
        }

        ~Server() {
            if (epoll_fd_ >= 0) close(epoll_fd_);
            if (listen_fd_ >= 0) close(listen_fd_);
        }

        // Spawns `thread_count` independent listener threads on cfg_.tcp_port
        void spawn_cluster(size_t thread_count) {
            running_.store(true, std::memory_order_relaxed);
            threads_.reserve(threads_.size() + thread_count);

            for (size_t i = 0; i < thread_count; ++i) {
                threads_.emplace_back([this]() { start_serv(); });
            }
        }

        void stop() {
            
        }

        int startserv(std::string path) {

            // Purani socket file agar bachi ho toh delete kar do
            unlink(path.c_str());

            // 1. Socket create karo
            int server_fd = socket(AF_UNIX, SOCK_STREAM, 0);
            if (server_fd == -1) {
                std::cerr << "Socket creation failed!\n";
                return 1;
            }

            // 2. Address bind karo
            struct sockaddr_un address;
            memset(&address, 0, sizeof(struct sockaddr_un));
            address.sun_family = AF_UNIX;
            strncpy(address.sun_path, path.c_str(), sizeof(address.sun_path) - 1);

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

            std::cout << "[Server] Listening on Unix socket: " << path << "\n";

            while(keep_running) {
                int client_fd = accept(server_fd, nullptr, nullptr);
                if (client_fd == -1) break;

                char buffer[256];
                memset(buffer, 0, sizeof(buffer));
                ssize_t bytes_read = read(client_fd, buffer, sizeof(buffer) - 1);

                if (bytes_read > 0) {
                    std::string msg(buffer);

                    // ⚠️ Zaroori: UI/Webview ko thread-safe tarike se dispatch karein
                    // w->dispatch([&w, msg]() {
                    // 		std::string js_code = "updateUI('" + msg + "');";
                    // 		w->eval(js_code);
                    // 		});

                    int cmd_id = buffer[0];
                    std::string data=msg.substr(1);
                    // 2nd byte se aage ka data (Payload) pass karo
                    // data[strlen(data)-2]='\0';
                    (this->*vtable[cmd_id])(data);
                }

                // Cleanup
                close(client_fd);
                close(server_fd);
                unlink(path.c_str());
            }	
        return 0;
    }

        string returnconfig() {

            nlohmann::json j;
            j["stocks"] = cfg.stocks;
            j["intervals"] = cfg.intervals;
            j["lookback_days"] = cfg.lookback_days;

            return j.dump();

        }

    private: 
        
        bool keep_running=true;

        string sock="/tmp/trader.sock";

        int listen_fd_ = -1, epoll_fd_ = -1;

        void request_stop(std::string value)
        {
            keep_running = 0;
        }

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

        bool keep_running = true;
        
        static void set_nonblocking(int fd) {
            int flags = fcntl(fd, F_GETFL, 0);
            fcntl(fd, F_SETFL, flags | O_NONBLOCK);
        }

        // Connects to the separate main C++ process's Unix socket
        int connect_unix_target() const {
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

        // Basic validation + pass-through to Unix socket
        // Wire format: [uint32_t body_len][1-byte cmd][payload...]
        bool validate_and_forward(int& unix_fd, const uint8_t* buf, size_t avail, size_t& consumed) {
            consumed = 0;
            if (avail < 5) return true; // Need at least 4-byte length + 1-byte cmd

            uint32_t body_len = 0;
            std::memcpy(&body_len, buf, sizeof(body_len));

            // Length sanity check: must contain at least 1-byte cmd and not exceed cap
            if (body_len == 0 || body_len > cfg_.max_payload_bytes + 1) {
                return false; // Invalid / oversized frame -> drop client
            }

            size_t total_frame = sizeof(uint32_t) + static_cast<size_t>(body_len);
            if (avail < total_frame) return true; // Partial frame; wait for more bytes

            if (unix_fd < 0) {
                unix_fd = connect_unix_target();
                if (unix_fd < 0) return true; // Retry next time if target isn't up yet
            }

            size_t sent = 0;
            while (sent < total_frame) {
                ssize_t w = send(unix_fd, buf + sent, total_frame - sent, MSG_NOSIGNAL);
                if (w <= 0) {
                    close(unix_fd);
                    unix_fd = -1;
                    break;
                }
                sent += static_cast<size_t>(w);
            }

            consumed = total_frame;
            return true;
        }
        
} server;