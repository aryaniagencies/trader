#pragma once

#include <string>
#include <iostream>
#include <fstream>

#include <nlohmann/json.hpp>

using namespace std;

struct AppConfig {

    vector<string> indices;
    vector<string> stocks;
    vector<string> options;
    vector<string> commodities;

    string apikey;
    string apisecret;
    string accesstoken;

    vector<string> intervals;
    int lookback_days;

    string ema_period;
    string rsi_period;
} cfg;

inline void load_config()
{
    
    std::fstream config("config", std::ios::in | std::ios::out);
    if (!config.is_open()) {
        throw std::runtime_error("Could not open config file");
    }

    nlohmann::json j;
    config >> j;

    cfg.indices      = j.at("indices").get<std::vector<std::string>>();
    cfg.stocks       = j.at("stocks").get<std::vector<std::string>>();
    cfg.options      = j.at("options").get<std::vector<std::string>>();
    cfg.commodities  = j.at("commodities").get<std::vector<std::string>>();

    cfg.apikey       = j.value("apikey", "");
    cfg.apisecret    = j.value("apisecret", "");
    cfg.accesstoken  = j.value("accesstoken", "");

    cfg.intervals     = j.at("intervals").get<std::vector<std::string>>();
    cfg.lookback_days = j.value("lookback_days", 20);

    cfg.ema_period = j.value("ema_period", "20");
    cfg.rsi_period = j.value("rsi_period", "14");

    config.close();

}

inline void printconfig() {

    cout<< cfg.apikey << " " <<
        cfg.accesstoken << "\n";
}

inline const bool config_loaded = []() {
    load_config();
    printconfig();
    return true;
}();