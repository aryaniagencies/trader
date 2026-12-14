#pragma once

#include "trader/log.hpp"

#include <chrono>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>
#include <thread>

#include <ta-lib/ta_libc.h>

#include <kitepp.hpp>
#include <trader/indicators.hpp>
#include <trader/config.hpp>
#include <trader/filters.hpp>

using namespace std;

namespace kc=kiteconnect;

class Analyzer {

public:

   Analyzer():Kite(cfg.apikey) {   

        if (TA_Initialize() != TA_SUCCESS) {
            std::cerr << "Failed to initialize TA-Lib\n"; return;
        }

        // kc::kite Kite(cfg.apikey);
        // ! [initializing kite]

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

            //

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
        //! [get orders]

        // [get order history]
        // std::vector<kc::order> OrderHistory = Kite.orderHistory("220929004253728");
        // for (const auto& i : OrderHistory) {
        //     std::cout << "status: " << i.status
        //               << " filled quantity: " << i.filledQuantity << '\n';
        // };
        //! [get order history]

        //! [get trades]
        std::vector<kc::trade> Trades = Kite.trades();
        std::cout << "Got total trades count: " << Trades.size() << "\n";
        //! [get trades]

        //! [get order trades]
        // std::vector<kc::trade> Trades = Kite.orderTrades("220929004253728");
        //! [get order trades]

        //! [get holdings]
        std::vector<kc::holding> holdings = Kite.holdings();
        for (const auto& i : holdings) {
            std::cout << "trading symbol: " << i.tradingsymbol << " average";
            std::cout << "Price: " << i.averagePrice << '\n';
        };
        //! [get holdings]

        //! [get positions]
        kc::positions Positions = Kite.getPositions();
        if (!Positions.day.empty()) {
            std::cout << "tradingsymbol: " << Positions.day[0].tradingsymbol
                      << " & quantity: " << Positions.day[0].quantity <<
                      '\n';
        };
        //! [get positions]

        //! [get historical data]
        //fetch symbols 
        fstream ofile(("instruments"), std::ios::in | std::ios::out);
        if(is_empty(ofile)) {
            instruments = Kite.getInstruments("");
            // cout << "Got instruments: " << instruments.size() << "\n";
            if(!saveinstruments(ofile)) {cout << "Error opening and saving file. Quitting\n"; exit(-1);}
        }
        if(!processinstruments(ofile)) {cout << "Unable to process instruments. Quitting\n"; exit(-1);}
        ofile.close();

        auto [from_str, to_str] = get_historical_range(cfg.lookback_days);
        int count=0;

        for(uint32_t i: stockids) {
            
            stock temp;
            temp.name=nse+":"+cfg.stocks[count];

            for(string intv: cfg.intervals) {

                interval tempint;
                tempint.name=intv;
                tempint.histdata=Kite.getHistoricalData(kc::historicalDataParams().InstrumentToken(i).From(from_str).To(to_str).Interval(intv));
                // cout << "Total candles found for: " << intv << " are: " << tempint.histdata.size() << "\n";
                if(!calculateindicators(tempint)) {cout << "Failed to calculate indicators. Quitting\n"; exit(-1);}
                temp.intervals.push_back(tempint);
                std::this_thread::sleep_for(std::chrono::milliseconds(350));
            
            }

            // temp.day = Kite.getHistoricalData(kc::historicalDataParams().InstrumentToken(stockids[i]).From(from_str).To(to_str).Interval("day"));
            // std::this_thread::sleep_for(std::chrono::milliseconds(350));
            // temp.hour4 = Kite.getHistoricalData(kc::historicalDataParams().InstrumentToken(i).From(from_str).To(to_str).Interval("4hour"));
            // std::this_thread::sleep_for(std::chrono::milliseconds(350));
            // temp.hour2 = Kite.getHistoricalData(kc::historicalDataParams().InstrumentToken(stockids[i]).From(from_str).To(to_str).Interval("2hour"));
            // std::this_thread::sleep_for(std::chrono::milliseconds(350));
            // temp.hour = Kite.getHistoricalData(kc::historicalDataParams().InstrumentToken(stockids[i]).From(from_str).To(to_str).Interval("hour"));
            // std::this_thread::sleep_for(std::chrono::milliseconds(350));
            // temp.minutes30 = Kite.getHistoricalData(kc::historicalDataParams().InstrumentToken(stockids[i]).From(from_str).To(to_str).Interval("30minutes"));
            // std::this_thread::sleep_for(std::chrono::milliseconds(350));
            
            // temp.ema20   = indicators::ema(hour4, 20);
            // temp.ema5 = indicators::ema(hour4, 5);
            // temp.ema2 = indicators::ema(hour4, 2);
            // temp.rsi   = indicators::rsi(hour4, 14);
            // temp.macd  = indicators::macd(hour4, 12, 26, 9);
            // temp.vwap  = indicators::vwap(hour4);
            // temp.avwap = indicators::avwap_from_datetime(hour4, from_str);

            // std::vector<double> outMACD(closes.size(), 0.0);
            // std::vector<double> outMACDSignal(closes.size(), 0.0);
            // std::vector<double> outMACDHist(closes.size(), 0.0);

            // TA_RetCode rc = TA_MACD(
            //     0,
            //     n - 1,
            //     closes.data(),
            //     12,
            //     26,
            //     9,
            //     &outBegIdx,
            //     &outNBElement,
            //     outMACD.data(),
            //     outMACDSignal.data(),
            //     outMACDHist.data()
            // );

            // if (rc == TA_SUCCESS && outNBElement > 0) {
            //     const int last = outNBElement - 1;
            //     temp.macd = outMACD[last];              // MACD line (EMA12 - EMA26)
            //     // double signal_val = outMACDSignal[last]; // Signal line (EMA9 of MACD)
            //     // double hist_val   = outMACDHist[last];   // Histogram (MACD - Signal)
            // } else {
            //     temp.macd = 0.0; // Not enough bars yet (needs ~34+ bars for 12/26/9)
            // }

            stocks.push_back(temp);
             
        }

        
        // std::vector<kc::historicalData> data = Kite.getHistoricalData(kc::historicalDataParams().InstrumentToken().From("2025-").To("2022-08-10 10:30:00").Interval("minute"));

        // if (initialized_ || config_.strategy_id.empty() || config_.symbols.empty() ||
        //     config_.analysis_candidate_ttl_ms <= 0) {
        //     return false;
        // }
        // for (const auto& symbol : config_.symbols) {
        //     historical_data_[symbol] = market_data.fetch_historical_data(symbol);
        // }
        // if (!business_logic_.initialize(config_, historical_data_)) {
        //     historical_data_.clear();
        //     return false;
        // }


        initialized_ = true;

        if(!filterstocks({0})) cout << "Couldnt find any decent stocks. Look harder!\n";  

        running=true;
        worker=std::thread(&Analyzer::run,this);

        log(trader::LogLevel::info, "initialized analyzer\n");
        count++;
    }

    void stop() {

        TA_Shutdown();

        running = false;
        if (worker.joinable()) {
            worker.join();
        }
    }

    int filterstocks(std::any filterids) {

        for(int filterid: std::any_cast<const std::vector<int>&>(filterids)) {

            for(stock temp: stocks) {

                switch (filterid) {
                    case 0: {
                        try {
                            int64_t vol = getTotalVolume(std::vector<string>{temp.name});
                            if (!temp.intervals.empty()) {
                                if(filters::rsicheck(vol, temp.intervals.front().rsi) 
                                    && filters::macd(temp.intervals.front().macd.back(), temp.intervals.front().macd_signal.back())
                                    && filters::vwapema200emacrossoverema5andema20(daily.intervals[1].close,temp.intervals[1].vwap.back(), temp.intervals[0].ema200.back(),temp.intervals[0].ema20.back())
                                ) std::cout << temp.name << " passed the all the filters\n";
                                else std::cout << temp.name << " did not pass the filter\n";
                            }
                        }
                        catch (kc::libException& e) {
                            std::cerr << "Error fetching volume for " << temp.name << ": " << e.what() << "\n";
                        } 
                        break;
                    }
                    case 1: {
                        break;
                    }
                    case 2: {
                        break;
                    }
                    default: {
                        std::cout << "Unable to find the desired filter\n";
                        return -1;
                    }
                }
            }
        }
        return true;
    }

private:

    kc::kite Kite;

    std::vector<kiteconnect::instrument> instruments;

    struct interval {
        string name;

        double rsi;
        double ema2;
        double ema5;
        double ema20;
        double sma20;
        vector<double> macd;
        vector<double> macd_signal;
        vector<double> vwap;
        vector<double> avwap;

        std::vector<kc::historicalData> histdata;
        std::vector<string> passedin;

    };

    struct stock {
        string name; 

        std::vector<interval> intervals;

        int successcount;
    };

    std::vector<stock> stocks;

    std::thread worker;
    vector<uint32_t> ids, stockids;
    std::string nse="NSE", bse="BSE";
    bool running=true;
    bool initialized_{false};

    bool calculateindicators(interval& temp) {

        std::vector<double> closes;
            
        closes.reserve(temp.histdata.size());
        for (const auto& bar : temp.histdata) {
            closes.push_back(bar.close); // adjust field name if your struct uses another name
        }

        const int n = static_cast<int>(closes.size());
        int beg = 0, nb = 0;

        // cout << "Closes size: " << closes.size() << "\n";
        
    // 1. EMA(2), EMA(5), EMA(20)
        std::vector<double> ema2_out(closes.size(), 0.0);
        temp.ema2 = get_last_ta(
            TA_EMA(0, n - 1, closes.data(), 2, &beg, &nb, ema2_out.data()),
            ema2_out, nb
        );

        std::vector<double> ema5_out(closes.size(), 0.0);
        temp.ema5 = get_last_ta(
            TA_EMA(0, n - 1, closes.data(), 5, &beg, &nb, ema5_out.data()),
            ema5_out, nb
        );

        std::vector<double> ema20_out(closes.size(), 0.0);
        temp.ema20 = get_last_ta(
            TA_EMA(0, n - 1, closes.data(), 20, &beg, &nb, ema20_out.data()),
            ema20_out, nb
        );

        temp.sma20 = indicators::calc_sma(temp.histdata, 20);

        // if(temp.vwap) temp.vwap= indicators::vwap(temp.histdata);
        // if(temp.avwap) temp.avwap= indicators::avwap_from_datetime(temp.histdata);

        // 2. RSI(14)
        std::vector<double> rsi14_out(closes.size(), 0.0);
        temp.rsi = get_last_ta(
            TA_RSI(0, n - 1, closes.data(), 14, &beg, &nb, rsi14_out.data()),
            rsi14_out, nb
        );

        temp.macd=indicators::calculate_macd(temp.histdata, 12, 26);
        temp.macd_signal=indicators::calculate_macd_signal(temp.macd, 9);

        temp.vwap = indicators::vwap(temp.histdata);

        temp.avwap = indicators::avwap_from_index(temp.histdata, 0);

        std::size_t last = temp.histdata.size() - 1;

        // std::cout << temp.histdata[last].datetime << " | Close: " << temp.histdata[last].close << " | EMA20: " << temp.ema20 << " | EMA5: " << temp.ema5 << " | RSI14: " << temp.rsi << " | Sig: " << " | VWAP: "  << temp.vwap.back() << " | AVWAP: " << temp.avwap.back() << '\n';
        
        if(temp.rsi<1) return false;

        return true;
               
    }

    int64_t getTotalVolume(const std::vector<string>& exchangeSymbol) {
    
        std::unordered_map<std::string, kc::quote> quotes = Kite.getQuote(exchangeSymbol);

        if(quotes[exchangeSymbol[0]].volume) return quotes[exchangeSymbol[0]].volume;

        return -1;
    }

    // int filterstocks(std::any filterids) {

    //     for(int filterid: std::any_cast<std::vector<int>>(filterids)) {

    //         for(stock temp: stocks) {

    //             switch (filterid) {
    //                 case 0: {
    //                     try {
    //                         int64_t vol = getTotalVolume(std::vector<string>{temp.name});
    //                         if (!temp.intervals.empty()) {
    //                             if(filters::rsicheck(vol, temp.intervals.front().rsi) 
    //                                 && filters::macd(temp.intervals.front().macd.back(), temp.intervals.front().macd_signal.back()
    //                                 && filters::vwapema200emacrossoverema5andema20(daily.intervals[1].close,temp.intervals[1].vwap.back(), temp.intervals[0].ema200.back(),temp.intervals[0].ema20.back());
    //                             ) cout << temp.name << " passed the all the filters\n";
    //                             else cout << temp.name << " did not pass the filter\n";
    //                         }
    //                     }
    //                     catch (kc::libException& e) {
    //                         std::cerr << "Error fetching volume for " << temp.name << ": " << e.what() << "\n";
    //                     } 
    //                     break;
    //                 }
    //                 case 1: {
    //                     break;
    //                 }
    //                 case 2: {
    //                     break;
    //                 }
    //                 default: {
    //                     std::cout << "Unable to find the desired filter\n";
    //                     return 1;
    //                 }
    //             }
    //         }
    //     }
    //     return 0;
    // }

    double get_last_ta(TA_RetCode rc, const std::vector<double>& out, int out_nb) {
        if (rc != TA_SUCCESS || out_nb <= 0) return 0.0;
        return out[static_cast<size_t>(out_nb) - 1];
    }

    int find_instrument_token(std::string& tradingsymbol, std::string& exchange) {
        // Pass "" to getInstruments("") if you want instruments across all exchanges
        // cout << "searching for: " << tradingsymbol << " in: " << exchange << endl;
        for (const auto& inst : instruments ) {
            if (inst.tradingsymbol == tradingsymbol && true) {
                // (exchange.empty() || inst.exchange == exchange)) {
                return inst.instrumentToken;
            }
        }
        return 0;
    }

    std::pair<std::string, std::string> get_historical_range(int days_back = 20) {
        using namespace std::chrono;

        auto now = system_clock::now();
        auto past = now - hours(24 * days_back);

        auto format_date = [](system_clock::time_point tp, const char* time_suffix) {
            std::time_t t = system_clock::to_time_t(tp);
            std::tm local_tm{};
        #ifdef _WIN32
                localtime_s(&local_tm, &t);
        #else
                localtime_r(&t, &local_tm);
        #endif
            std::ostringstream oss;
            oss << std::put_time(&local_tm, "%Y-%m-%d") << ' ' << time_suffix;
            return oss.str();
        };

        return {
            format_date(past, "09:15:00"), // from
            format_date(now,  "15:30:00")  // to
        };
    }

    void printcandles(vector<kc::historicalData>& candles) {
        if (candles.empty()) {
            std::cout << "No candles to display.\n";
            return;
        }

        // cout << "Stock ID: " << candles << "\n";

        std::cout << std::fixed << std::setprecision(2);
        for (const auto& c : candles) {
            std::cout << c.datetime
                    << " | O: " << c.open
                    << " | H: " << c.high
                    << " | L: " << c.low
                    << " | C: " << c.close
                    << " | V: " << c.volume
                    << " | OI: " << c.OI << '\n';
        }

    }

    void run() {
        cout << "Running indefinitely\n";
        while (running) {
            std::this_thread::sleep_for(std::chrono::milliseconds(3000));
        }
    }

    int rating() {

        for(int i=0;i<5;i++) {

            if(true) {}
        }
    }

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

    bool is_empty(fstream& temp) {

        if (!temp.is_open()) {
            return true; // or handle closed stream separately
        }
        return temp.peek() == std::ifstream::traits_type::eof();
    }

    int lines(fstream& temp) {

        int lines=0;
        string line;
        temp.clear(); temp.seekg(0, std::ios::beg);

        while(getline(temp, line)) {lines++;}

        return lines;
    }

    bool saveinstruments(fstream& ofile) {

        int lines =0 ;
        ofile.clear(); ofile.seekg(0, std::ios::beg);

        for(const auto& inst: instruments) {
            ofile << inst.tradingsymbol+ "\x1f" + 
                inst.name + "\x1f" +
                std::to_string(inst.instrumentToken)+ "\x1f" + 
                inst.exchange + "\x1f" + 
                inst.instrumentType + "\x1f" + 
                inst.segment + "\n";

                lines++;

        }

        if(lines ==0) {return false;}
        cout << "Total number of lines saved: " << lines << "\n";

        instruments.clear();

        return true;
    }

    bool processinstruments(fstream& ofile) {
        string line;
        int successcount=0;

        ofile.clear(); ofile.seekg(0, std::ios::beg);

        size_t line_num;
        while (getline(ofile, line)) {
            ++line_num;
            if (line.empty()) {
                continue;
            }

            std::stringstream ss(line);
            std::vector<std::string> cols;
            std::string field;

            while(std::getline(ss, field, '\x1f')) {
                cols.push_back(field);
            }

            // Adjust indices to match your actual column positions
            if (cols.size() < 3) {
                std::cerr << "Line " << line_num << " has fewer columns than expected\n";
                continue;
            }

            const std::string& symbol = cols[0];
            // cols[1] might be "NSE EQ" (spaces preserved!)
            uint32_t token = 0;
            try {
                token = static_cast<uint32_t>(std::stoul(cols[2]));
            } catch (const std::exception&) {
                std::cerr << "Invalid token on line " << line_num << ": " << cols[2] << "\n";
                continue;
            }

            for (const auto& temp : cfg.stocks) {
                if (temp == symbol) {
                    stockids.push_back(token);
                    std::cout << "Found stock id: " << symbol << ", " << token << "\n";
                    successcount++;
                }
            }
            
            // cout << "Comparing " << temp << " with: " << symbol << "\n";
            // if(temp==symbol) {
            //     stockids.push_back(token);
            //     cout << "Found stock id: " << symbol << ", " << token << "\n";
            //     break;
            // }
            // successcount++;
        }
        if(successcount==0) {return false;}
        cout << "Stock IDs matched: "<< stockids.size() << "\n";
        return true;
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