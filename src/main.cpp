#include <any>
#include <atomic>
#include <charconv>
#include <cstdint>
#include <cstdio>
#include <iostream>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <cerrno>
#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include <trader/config.hpp>
#include <trader/analyzer.hpp>
#include <trader/log.hpp>
#include <trader/main_module.hpp>
#include <trader/trader.hpp>

#include <kitepp.hpp>

namespace {

class MainModule {
public:
    int dispatch(const trader::MainRequest& request)
    {
        std::lock_guard lock(dispatch_mutex_);
        switch (request.command) {
        case trader::MainCommand::start_cluster:
            return start_cluster(request.payload);
        case trader::MainCommand::stop_server:
            keep_running_.store(false);
            return 1;
        case trader::MainCommand::filter_stocks:
            return filter_stocks(request.payload);
        case trader::MainCommand::place_order:
            return place_order(request);
        }

        trader::log(trader::LogLevel::warning, "Received an unknown command");
        return -1;
    }

    int run()
    {
        constexpr const char* socket_path = "/tmp/trader.sock";
        const int server_fd = ::socket(AF_UNIX, SOCK_STREAM, 0);
        if (server_fd == -1) {
            std::perror("socket");
            return -1;
        }

        sockaddr_un address{};
        address.sun_family = AF_UNIX;
        std::snprintf(address.sun_path, sizeof(address.sun_path), "%s", socket_path);
        ::unlink(socket_path);

        if (::bind(server_fd, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == -1) {
            std::perror("bind");
            ::close(server_fd);
            return -1;
        }
        if (::listen(server_fd, 8) == -1) {
            std::perror("listen");
            ::close(server_fd);
            ::unlink(socket_path);
            return -1;
        }

        int exit_code = 0;
        while (keep_running_.load()) {
            pollfd listener{server_fd, POLLIN, 0};
            const int ready = ::poll(&listener, 1, 250);
            if (ready == -1) {
                if (errno == EINTR) {
                    continue;
                }
                std::perror("poll");
                exit_code = -1;
                break;
            }
            if (ready == 0) {
                continue;
            }

            const int client_fd = ::accept(server_fd, nullptr, nullptr);
            if (client_fd == -1) {
                if (errno == EINTR) {
                    continue;
                }
                std::perror("accept");
                exit_code = -1;
                break;
            }

            serve_client(client_fd);
            ::close(client_fd);
        }

        ::close(server_fd);
        ::unlink(socket_path);
        return exit_code;
    }

private:
    static bool parse_integer(std::string_view text, int& value)
    {
        if (text.empty()) {
            return false;
        }
        const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
        return result.ec == std::errc{} && result.ptr == text.data() + text.size();
    }

    static bool parse_filter_ids(std::string_view text, std::vector<int>& ids)
    {
        ids.clear();
        while (!text.empty()) {
            const auto delimiter = text.find_first_of(", \t");
            const auto token = text.substr(0, delimiter);
            int id = 0;
            if (!parse_integer(token, id)) {
                return false;
            }
            ids.push_back(id);
            if (delimiter == std::string_view::npos) {
                break;
            }
            text.remove_prefix(delimiter + 1);
            while (!text.empty() && (text.front() == ',' || text.front() == ' ' || text.front() == '\t')) {
                text.remove_prefix(1);
            }
        }
        return !ids.empty();
    }

    int dispatch_wire_message(std::uint8_t command, std::string_view payload)
    {
        trader::MainRequest request{
            static_cast<trader::MainCommand>(command), std::string(payload), std::nullopt};
        if (command == static_cast<std::uint8_t>(trader::MainCommand::place_order)) {
            trader::log(trader::LogLevel::warning,
                        "Place-order socket payload decoding is not configured");
            return -1;
        }
        if (command == static_cast<std::uint8_t>(trader::MainCommand::filter_stocks)) {
            std::vector<int> filter_ids;
            if (!parse_filter_ids(payload, filter_ids)) {
                trader::log(trader::LogLevel::warning, "Invalid filter ID payload");
                return -1;
            }
            request.payload = std::move(filter_ids);
        }
        return trader::dispatch_main_request(request);
    }

    int start_cluster(const std::any& payload)
    {
        int requested = 0;
        if (const auto* mode = std::any_cast<int>(&payload)) {
            requested = *mode;
        } else if (const auto* text = std::any_cast<std::string>(&payload)) {
            if (!parse_integer(*text, requested)) {
                trader::log(trader::LogLevel::warning, "Invalid start-cluster payload");
                return -1;
            }
        } else {
            trader::log(trader::LogLevel::warning, "Invalid start-cluster payload type");
            return -1;
        }

        if (requested != 1) {
            trader::log(trader::LogLevel::warning, "Unsupported start-cluster mode");
            return -1;
        }

        constexpr std::size_t cluster_size = 4;
        while (traders_.size() < cluster_size) {
            const bool interactive_login = traders_.empty();
            traders_.emplace_back(std::make_unique<Trader>(
                cfg.apikey, cfg.apisecret, interactive_login));
        }
        return 1;
    }

    int filter_stocks(const std::any& payload)
    {
        auto* filter_ids = std::any_cast<std::vector<int>>(&payload);
        if (filter_ids == nullptr) {
            trader::log(trader::LogLevel::warning, "Invalid filter-stocks payload");
            return -1;
        }
        return analyzer_.filterstocks(*filter_ids);
    }

    int place_order(const trader::MainRequest& request)
    {
        if (!request.trader_index || *request.trader_index >= traders_.size()) {
            trader::log(trader::LogLevel::warning, "Place-order request has no valid trader instance");
            return -1;
        }

        const auto* order = std::any_cast<kiteconnect::order>(&request.payload);
        if (order == nullptr) {
            trader::log(trader::LogLevel::warning, "Invalid place-order payload");
            return -1;
        }
        auto order_copy = *order;
        return traders_[*request.trader_index]->place_order(order_copy);
    }

    void serve_client(int client_fd)
    {
        char buffer[1024];
        ssize_t bytes_read = 0;
        while ((bytes_read = ::recv(client_fd, buffer, sizeof(buffer), 0)) > 0) {
            const auto command = static_cast<std::uint8_t>(
                static_cast<unsigned char>(buffer[0]));
            const std::string_view payload(buffer + 1, static_cast<std::size_t>(bytes_read - 1));
            const int response = dispatch_wire_message(command, payload);
            const auto* response_bytes = reinterpret_cast<const char*>(&response);
            std::size_t sent = 0;
            while (sent < sizeof(response)) {
                const ssize_t count = ::send(client_fd, response_bytes + sent,
                                              sizeof(response) - sent, MSG_NOSIGNAL);
                if (count == -1 && errno == EINTR) {
                    continue;
                }
                if (count <= 0) {
                    if (count == -1) {
                        std::perror("send");
                    }
                    return;
                }
                sent += static_cast<std::size_t>(count);
            }
        }
        if (bytes_read == -1) {
            std::perror("recv");
        }
    }

    Analyzer analyzer_;
    std::vector<std::unique_ptr<Trader>> traders_;
    std::mutex dispatch_mutex_;
    std::atomic<bool> keep_running_{true};
};

MainModule& main_module()
{
    static MainModule module;
    return module;
}

} // namespace

int trader::dispatch_main_request(const MainRequest& request)
{
    return main_module().dispatch(request);
}

int main()
{
    return main_module().run();
}
