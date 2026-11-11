#include "trader/log.hpp"
// #include "trader/kite_broker.hpp"
// #include "trader/paper_broker.hpp"
// #include "trader/scheduler.hpp"
// #include "trader/trader.hpp"
// #include "trader/websocket_server.hpp"

#include <csignal>
#include <charconv>
#include <cstdlib>
#include <exception>
#include <memory>
#include <string>
#include <thread>
#include <vector>
#include <sys/socket.h>
#include <sys/un.h>
#include <trader/analyzer.hpp>

#define MSOCK "/tmp/algo.socket"

using namespace std;

typedef void (*cmdfunc)(string);
cmdfunc vtable[256];

bool keep_running = true;

std::vector<Analyzer> analyzers;

void request_stop(string value)
{
    keep_running = 0;
}

// trader::StrategyConfig load_config()
// {
//     trader::StrategyConfig config;
//     const auto* strategy_id = std::getenv("TRADER_STRATEGY_ID");
//     config.strategy_id = strategy_id == nullptr ? "paper-demo" : strategy_id;

//     const auto* symbols = std::getenv("TRADER_SYMBOLS");
//     std::string symbol_list = symbols == nullptr ? "RELIANCE,TCS" : symbols;
//     for (std::size_t start = 0; start < symbol_list.size();) {
//         const auto separator = symbol_list.find(',', start);
//         auto symbol = symbol_list.substr(start, separator - start);
//         if (!symbol.empty()) {
//             const auto exchange_separator = symbol.find(':');
//             config.symbols.push_back(exchange_separator == std::string::npos
//                                          ? std::move(symbol)
//                                          : symbol.substr(exchange_separator + 1));
//         }
//         if (separator == std::string::npos) {
//             break;
//         }
//         start = separator + 1;
//     }

//     const auto* capital = std::getenv("TRADER_ALLOCATED_CAPITAL");
//     config.allocated_capital = capital == nullptr ? 100000.0 : std::strtod(capital, nullptr);
//     const auto* drawdown = std::getenv("TRADER_MAX_DRAWDOWN");
//     config.risk_limits.max_drawdown = drawdown == nullptr ? 0.0 : std::strtod(drawdown, nullptr);
//     const auto* stop_loss = std::getenv("TRADER_STOP_LOSS_LIMIT");
//     config.risk_limits.stop_loss_limit = stop_loss == nullptr ? 0.0 : std::strtod(stop_loss, nullptr);
//     const auto* max_position = std::getenv("TRADER_MAX_POSITION_SIZE");
//     config.risk_limits.max_position_size = max_position == nullptr ? 0 : std::atoi(max_position);
//     const auto* live_orders = std::getenv("TRADER_LIVE_ORDERS");
//     config.live_orders_enabled = live_orders != nullptr && std::string{live_orders} == "true";
//     return config;
// }

// std::vector<std::string> split_symbols(const std::string& symbols)
// {
//     std::vector<std::string> result;
//     for (std::size_t start = 0; start < symbols.size();) {
//         const auto separator = symbols.find(',', start);
//         auto symbol = symbols.substr(start, separator - start);
//         if (!symbol.empty()) {
//             result.push_back(std::move(symbol));
//         }
//         if (separator == std::string::npos) {
//             break;
//         }
//         start = separator + 1;
//     }
//     return result;
// }

// bool parse_positive_int(const std::string& text, int& value)
// {
//     int parsed{};
//     const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), parsed);
//     if (error != std::errc{} || end != text.data() + text.size() || parsed <= 0) {
//         return false;
//     }
//     value = parsed;
//     return true;
// }

// bool parse_port(const char* value, std::uint16_t& port)
// {
//     unsigned int parsed{};
//     const std::string text{value};
//     const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), parsed);
//     if (error != std::errc{} || end != text.data() + text.size() || parsed == 0 ||
//         parsed > 65535) {
//         return false;
//     }
//     port = static_cast<std::uint16_t>(parsed);
//     return true;
// }

// bool parse_worker_count(const char* value, std::size_t& count)
// {
//     unsigned int parsed{};
//     const std::string text{value};
//     const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), parsed);
//     if (error != std::errc{} || end != text.data() + text.size() || parsed == 0) {
//         return false;
//     }
//     count = parsed;
//     return true;
// }

// } // namespace

void gotmsg(string data) {

    std::cout << "Got message: " << data << std::endl;
}

int startserv(string path) {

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
			string data=msg.substr(1);
			// 2nd byte se aage ka data (Payload) pass karo
			// data[strlen(data)-2]='\0';
			vtable[cmd_id](data);
		}

		// Cleanup
		close(client_fd);
		close(server_fd);
		unlink(path.c_str());
	}	
	return 0;
}

void startcluster(string value) {
    int val=std::stoi(value);
    if(val==1) {
        int count;
        while(count<4) {
            analyzers.emplace_back();
            count++;
        }
    }
    else {

        
    }
    return;

}

int main(int argc, char** argv) {

    /* std::string role = argc > 1 ? argv[1] : "scheduler";
    if (role == "--role" && argc > 2) {
        role = argv[2];
        argv += 1;
        argc -= 1;
    }

    if (role == "analyzer") {
        std::uint16_t port = 8766;
        const char* host = "127.0.0.1";
        if (argc > 2) {
            host = argv[2];
        }
        if (argc > 3 && !parse_port(argv[3], port)) {
            trader::log(trader::LogLevel::error, "invalid analyzer worker port");
            return 2;
        }
        return trader::run_analyzer_worker(host, port) ? 0 : 1;
    }
    if (role != "scheduler") {
        trader::log(trader::LogLevel::error, "usage: trader [scheduler [port] | analyzer [host [port]]]");
        return 2;
    }
        */

        /* 
    const auto config = load_config();
    const auto* configured_symbols = std::getenv("TRADER_SYMBOLS");
    const auto instrument_specs = split_symbols(
        configured_symbols == nullptr ? "RELIANCE,TCS" : configured_symbols);
    const auto broker_name = std::getenv("TRADER_BROKER");
    std::unique_ptr<trader::Broker> broker;
    if (broker_name == nullptr || std::string{broker_name} == "paper") {
        broker = std::make_unique<trader::PaperBroker>();
    } else if (std::string{broker_name} == "zerodha") {
        int history_days = 30;
        const auto history_days_text = std::getenv("TRADER_KITE_HISTORY_DAYS");
        if (history_days_text != nullptr &&
            !parse_positive_int(history_days_text, history_days)) {
            trader::log(trader::LogLevel::error, "invalid TRADER_KITE_HISTORY_DAYS");
            return 2;
        }
        broker = std::make_unique<trader::KiteBroker>(
            instrument_specs,
            std::getenv("TRADER_KITE_DEFAULT_EXCHANGE") == nullptr
                ? "NSE"
                : std::getenv("TRADER_KITE_DEFAULT_EXCHANGE"),
            std::getenv("TRADER_KITE_PRODUCT") == nullptr
                ? "CNC"
                : std::getenv("TRADER_KITE_PRODUCT"),
            std::getenv("TRADER_KITE_HISTORY_INTERVAL") == nullptr
                ? "day"
                : std::getenv("TRADER_KITE_HISTORY_INTERVAL"),
            history_days);
    } else {
        trader::log(trader::LogLevel::error, "TRADER_BROKER must be 'paper' or 'zerodha'");
        return 2;
    }

    trader::Trader algo(config, *broker); */
    // std::uint16_t worker_port = 8766;
    // std::size_t worker_count = 1;
    // if (argc > 2 && !parse_port(argv[2], worker_port)) {
    //     trader::log(trader::LogLevel::error, "invalid scheduler worker port");
    //     return 2;
    // }
    // if (argc > 3 && !parse_worker_count(argv[3], worker_count)) {
    //     trader::log(trader::LogLevel::error, "invalid analyzer worker count");
    //     return 2;
    // }
    // if (worker_count > config.symbols.size()) {
    //     trader::log(trader::LogLevel::error, "worker count cannot exceed configured symbol count");
    //     return 2;
    // }

    //trader::WebSocketServer websocket_server(8765);
    //std::thread([&websocket_server] { websocket_server.run(); }).detach();
    vtable[1]=gotmsg;
    vtable[99]=request_stop;
    vtable[11]=startcluster;

    //Start Worker Cluster
    startcluster("1");
    // startcluster(2);

    // std::signal(SIGINT, request_stop("1"));
    // std::signal(SIGTERM, request_stop("1"));

    // trader::Scheduler scheduler(*broker, algo, websocket_server, worker_port, worker_count);
    try {
        startserv(MSOCK);
    } catch (const std::exception& error) {
        trader::log(trader::LogLevel::error, std::string("scheduler initialization failed: ") + error.what());
        // algo.stop();
        return 1;
    }
    return 0;
}