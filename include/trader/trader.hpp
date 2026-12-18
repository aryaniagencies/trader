#pragma once

#include "trader/types.hpp"

#include <kitepp.hpp>

#include <chrono>
#include <string>
#include <vector>
#include <thread>

namespace kc=kiteconnect;

struct PnlSnapshot {
    double realized{};
    double unrealized{};
    double total{};
};

class Trader {
public:

    Trader(std::string apikey=cfg.apikey, std::string apisecret=cfg.apisecret, bool runordont=false):Kite(cfg.apikey) {

        if(!runordont) return;

        string temp;
        cout << "Do you already have access token? " ;
        cin >> temp;

        if(temp=="n") {
            
            // ! [obtaining login url]
            std::cout << "login URL: " << Kite.loginURL() << '\n';
            std::cout << "login with this URL and obtain the request token\n";
            // ! [obtaining login url]

            // ! [obtaining access token]
            std::cout << "Press enter and enter the URL in browser\n";
            // std::cin >> reqtoken;

            string reqtoken = wait_for_request_token(2431);

            cfg.accesstoken = Kite.generateSession(reqtoken, cfg.apisecret).tokens.accessToken;

        }

        std::cout << "access token: " << cfg.accesstoken << "\n";
        // ! [obtaining access token]

        // ! [settting access token]
        Kite.setAccessToken(cfg.accesstoken);
        //Kite.setcfg.accesstoken(std::getenv("KITE_ACCESS_TOKEN"));
        // ! [settting access token]

        //! [get user profile]
        kc::userProfile profile = Kite.profile();
        std::cout << "Welcome " << profile.userName << '\n';
        //! [get user profile]

        //! [get orders]
        std::vector<kc::order> Orders = Kite.orders();
        cout << "You orders list: \n";
        for (const auto& i : Orders) {
            std::cout << "order ID: " << i.orderID << " status: " << i.status << "\n";
        }

    }

    bool initialize() {}
    bool start();
    void stop();

    // void on_tick(const MarketTick& tick);
    // void on_bar(const Bar& bar);
    // void on_order_update(const OrderUpdate& update);

    // std::vector<OrderResult> consume_analysis_result(const AnalysisResult& result);
    // bool risk_check(const Order& order, std::string* reason = nullptr) const;
    
    int place_order(kc::order& order) {

        // place an order using Zerodhas Kite API in kitepp.hpp
        std::string orderId = Kite.placeOrder(kc::placeOrderParams()
                                                  .Symbol(order.tradingsymbol)
                                                  .Exchange(order.exchange)
                                                  .TransactionType(order.transactionType)
                                                  .OrderType(order.orderType)
                                                  .Quantity(order.quantity)
                                                  .Product(order.product)
                                                  .Variety(order.variety)
                                                  .Validity(order.validity));
        if (!orderId.empty()) {
            std::cout << "order ID: " << orderId << "\n";
            return 1; 
        }
        std::cout<< "Failed to process transaction\n";
        return -1;

    }
    // int cancel_order(const std::string& order_id) {

    //     std::string cancelledOrderId = Kite.cancelOrder(kc::cancelOrderParams().OrderId(order_id));
    //     if (!cancelledOrderId.empty()) {
    //         std::cout << "order ID: " << cancelledOrderId << "\n";
    //         return 1;
    //     }
    //     std::cout << "failed to cancel order\n";
    //     return -1;
    // }
    int modify_order(const std::string& order_id, kc::order& replacement) {

        std::string modifiedOrderId =
            Kite.modifyOrder(kc::modifyOrderParams()
                                 .OrderId(replacement.orderID)
                                 .OrderType(replacement.orderType)
                                 .Quantity(replacement.quantity)
                                 .Variety(replacement.variety));
        if (!modifiedOrderId.empty()) {
            std::cout << "order ID: " << modifiedOrderId << "\n";
            return 1;
        }
        std::cout << "failed to modify order\n";
        return -1;
    }
    
    // OrderResult square_off_all();
    // OrderResult square_off_symbol(const std::string& symbol);

    // PnlSnapshot calculate_pnl();
    // const StrategyConfig& config() const;
    // const RuntimeState& state() const;
    // void register_contract(const FoContract& contract);
    // std::optional<Greeks> calculate_greeks(
    //     const FoContract& contract,
    //     double risk_free_rate = 0.06,
    //     std::chrono::system_clock::time_point now = std::chrono::system_clock::now()) const;
    // static double get_atm_strike(double underlying_price, double strike_interval);
    // static double select_strike(
    //     double underlying_price,
    //     double strike_interval,
    //     OptionType option_type,
    //     int moneyness_steps);

    // bool check_expiry_cutoff(
    //     const FoContract& contract,
    //     const std::string& exchange_local_date,
    //     std::chrono::minutes exchange_local_time,
    //     std::chrono::minutes cutoff = std::chrono::hours(15) + std::chrono::minutes(15));
    // bool auto_rollover(const FoContract& current_contract, const FoContract& next_contract);
    // std::optional<MarginSnapshot> check_span_margin(const std::vector<Order>& orders);
    // OrderResult place_multi_leg_order(const std::vector<Order>& orders);
    // OrderResult delta_neutral_adjustment(
    //     const std::string& exchange,
    //     const std::string& underlying_symbol,
    //     int lot_size,
    //     double delta_tolerance = 0.5);
    // OrderResult gamma_scalping(
    //     const std::string& exchange,
    //     const std::string& underlying_symbol,
    //     int lot_size,
    //     double minimum_underlying_move);

private:

    kc::kite Kite;
    std::string apikey, apisecret, accesstoken;

    static std::string position_key(const std::string& exchange, const std::string& symbol);
    bool validate_config() const;
    bool risk_check(const kc::order& order, const std::string& excluded_order_id, std::string* reason) const;
    bool risk_check(
        kc::order& order,
        const std::string& excluded_order_id,
        const std::vector<kc::order>& preceding_orders,
        std::string* reason) const;
    // OrderResult square_off_instrument(const std::string& exchange, const std::string& symbol);
    void apply_fill(const kc::order& order, int quantity, double price);
    double portfolio_delta(const std::string& underlying_symbol) const;
    double portfolio_gamma(const std::string& underlying_symbol) const;
    // OrderResult submit_unchecked(const kc::order& order);

    // StrategyConfig config_;
    // Broker& broker_;
    // RuntimeState state_;
    bool initialized_{false};
    double peak_pnl_{};
    std::uint64_t last_analysis_sequence_{};
    std::unordered_map<std::string, double> latest_prices_;
    // std::unordered_map<std::string, FoContract> contracts_;
    std::vector<kc::order> orders;
    std::unordered_map<std::string, double> last_gamma_hedge_prices_;

    std::thread worker;

    // ThreadQueue<Ticker>& ticker_in_;
    // ThreadQueue<TradeSignal>& signal_out_;


    std::string extract_query_param(const std::string& target, const std::string& key) {
        auto q_pos = target.find('?');
        if (q_pos == std::string::npos) {
            return {};
        }
        std::string query = target.substr(q_pos + 1);
        // Strip HTTP version if present (e.g., " HTTP/1.1")
        auto sp_pos = query.find(' ');
        if (sp_pos != std::string::npos) {
            query = query.substr(0, sp_pos);
        }

        std::string needle = key + "=";
        size_t start = 0;
        while ((start = query.find(needle, start)) != std::string::npos) {
            if (start == 0 || query[start - 1] == '&') {
                size_t val_start = start + needle.size();
                size_t val_end = query.find('&', val_start);
                return (val_end == std::string::npos)
                        ? query.substr(val_start)
                        : query.substr(val_start, val_end - val_start);
            }
            start += needle.size();
        }
        return {};

    }

    std::string wait_for_request_token(int port) {
        int server_fd = ::socket(AF_INET, SOCK_STREAM, 0);
        if (server_fd < 0) {
            return {};
        }

        int opt = 1;
        ::setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(static_cast<uint16_t>(port));
        ::inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);

        if (::bind(server_fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0 ||
            ::listen(server_fd, 4) < 0) {
            ::close(server_fd);
            return {};
        }

        std::string token;
        while (token.empty()) {
            int client_fd = ::accept(server_fd, nullptr, nullptr);
            if (client_fd < 0) {
                continue;
            }

            char buf[4096];
            ssize_t n = ::recv(client_fd, buf, sizeof(buf) - 1, 0);
            if (n > 0) {
                buf[n] = '\0';
                std::string req(buf);
                // First line looks like: GET /?action=login&...&request_token=... HTTP/1.1
                auto line_end = req.find("\r\n");
                std::string first_line = (line_end == std::string::npos) ? req : req.substr(0, line_end);

                if (first_line.rfind("GET ", 0) == 0) {
                    std::string target = first_line.substr(4);
                    std::string status = extract_query_param(target, "status");
                    token = extract_query_param(target, "request_token");

                    const char* body = token.empty()
                                        ? "<html><body><h3>No request_token received.</h3></body></html>"
                                        : "<html><body><h3>Login received. You can close this tab.</h3></body></html>";
                    std::string response =
                        "HTTP/1.1 200 OK\r\n"
                        "Content-Type: text/html; charset=utf-8\r\n"
                        "Connection: close\r\n"
                        "Content-Length: " + std::to_string(std::strlen(body)) + "\r\n\r\n" + body;
                    ::send(client_fd, response.data(), response.size(), 0);

                    if (!token.empty() && status == "success") {
                        ::close(client_fd);
                        break;
                    }
                    token.clear();
                }
            }
            ::close(client_fd);
        }

        ::close(server_fd);
        return token;
    }
 
};