#pragma once

#include "trader/business_logic.hpp"
#include "trader/market_data_provider.hpp"
#include "trader/types.hpp"
#include "trader/log.hpp"

#include <chrono>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>
#include <thread>
// namespace trader {

#include <kitepp.hpp>

namespace kc=kiteconnect;

class Analyzer {

public:

    Analyzer() {

        kc::kite Kite(Analyzer::apikey);
        // ! [initializing kite]

        // ! [obtaining login url]
        std::cout << "login URL: " << Kite.loginURL() << '\n';
        std::cout << "login with this URL and obtain the request token\n";
        // ! [obtaining login url]

        // ! [obtaining access token]
        std::cout << "enter obtained request token: ";
        std::cin >> Analyzer::reqtoken;

        std::string accesstoken = Kite.generateSession(reqtoken, apisecret).tokens.accessToken;
        std::cout << "access token: " << accesstoken << "\n";
        // ! [obtaining access token]

        // ! [settting access token]
        Kite.setAccessToken(accesstoken);
        //Kite.setaccesstoken(std::getenv("KITE_ACCESS_TOKEN"));
        // ! [settting access token]

        //! [get user profile]
        kc::userProfile profile = Kite.profile();
        std::cout << "name: " << profile.userName << '\n';
        std::cout << "email: " << profile.email << '\n';
        //! [get user profile]

        //! [get orders]
        std::vector<kc::order> Orders = Kite.orders();
        // for (const auto& i : Orders) {
        //     std::cout << "order ID: " << i.orderID << " status: " << i.status
        //   << "\n";
        // }
        //! [get orders]

        //! [get order history]
        std::vector<kc::order> OrderHistory = Kite.orderHistory("220929004253728");
        // for (const auto& i : OrderHistory) {
        //     std::cout << "status: " << i.status
        //               << " filled quantity: " << i.filledQuantity << '\n';
        // };
        //! [get order history]

        //! [get trades]
        std::vector<kc::trade> Trades = Kite.trades();
        //! [get trades]

        //! [get order trades]
        //std::vector<kc::trade> Trades = Kite.orderTrades("220929004253728");
        //! [get order trades]

        //! [get holdings]
        std::vector<kc::holding> holdings = Kite.holdings();
        // for (const auto& i : holdings) {
        //     std::cout << "trading symbol: " << i.tradingsymbol << " average
        //     price: " << i.averagePrice << '\n';
        // };
        //! [get holdings]

        //! [get positions]
        kc::positions Positions = Kite.getPositions();
        // if (!Positions.day.empty()) {
        //     std::cout << "tradingsymbol: " << Positions.day[0].tradingsymbol
        //               << " & quantity: " << Positions.day[0].quantity <<
        //               '\n';
        // };
        //! [get positions]

        //! [get historical data]
        std::vector<kc::historicalData> data = Kite.getHistoricalData(kc::historicalDataParams().InstrumentToken(5633).From("2022-07-02 09:30:00").To("2022-08-10 10:30:00").Interval("minute"));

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
    // initialized_ = true;

    running=true;
    worker=std::thread(&Analyzer::run,this);

    log(trader::LogLevel::info, "initialized analyzer\n");
    }

    void stop() {

        running = false;
        if (worker.joinable()) {
            worker.join();
        }
    }

private:
    
    std::thread worker;
    std::string indices[10]={
    "^NSEI",       
    "^NSEBANK",    
    "^CNXIT",      
    "^CNXPHARMA",  
    "^CNXAUTO",    
    "^CNXMETAL" 
    }, stocks[30]= {
     "RELIANCE.NS",
    "HDFCBANK.NS",
    "ICICIBANK.NS",
    "SBIN.NS",
    "AXISBANK.NS",
    "KOTAKBANK.NS",
    "INFY.NS",
    "TCS.NS",
    "WIPRO.NS",
    "HCLTECH.NS",
    "LT.NS",
    "BHARTIARTL.NS",
    "ITC.NS",
    "TATASTEEL.NS",
    "JSWSTEEL.NS",
    "ADANIENT.NS",
    "ADANIPORTS.NS",
    "MARUTI.NS",
    "M&M.NS",
    "TATAMOTORS.NS",
    "SUNPHARMA.NS",
    "AXISBANK.NS",
    "BAJFINANCE.NS",
    "BAJAJFINSV.NS",
    "HINDALCO.NS",
    "COALINDIA.NS",
    "NTPC.NS",
    "POWERGRID.NS",
    "ONGC.NS",
    "TITAN.NS"
    };
    std::string apikey="";
    std::string apisecret="";
    std::string reqtoken="";
    std::string accesstoken="";
    bool running=true;
    // StrategyConfig config_;
    // BusinessLogic& business_logic_;
    // std::uint64_t sequence_{};
    bool initialized_{false};
    void run() {
        while (running) {
            std::this_thread::sleep_for(std::chrono::milliseconds(3000));
        }
    }

    // std::unordered_map<std::string, std::vector<Bar>> historical_data_;
};