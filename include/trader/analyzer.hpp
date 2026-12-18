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
#include <trader/optionschainanalyzer.hpp>
#include <trader/sqlite.hpp>

namespace kc=kiteconnect;
using namespace std;

class Analyzer {

public:

    // Implement this interface with the application's chosen database driver.
    // The existing fstream-based overloads remain available for compatibility.
    class InstrumentDatabase {
    public:
        virtual ~InstrumentDatabase() = default;
        virtual bool upsertInstrument(const std::string& tradingsymbol,
                                      const std::string& name,
                                      uint32_t instrumentToken,
                                      const std::string& exchange,
                                      const std::string& instrumentType,
                                      const std::string& segment) = 0;
        virtual bool findInstrumentToken(const std::string& tradingsymbol,
                                         uint32_t& instrumentToken) = 0;
    };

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
        // Fetch and cache instruments in SQLite.

        sqlite3* instrumentDb = nullptr;
        if (sqlite3_open("instruments.db", &instrumentDb) != SQLITE_OK) {
            std::cerr << "Failed to open instruments database: "
                      << (instrumentDb ? sqlite3_errmsg(instrumentDb) : "unknown") << '\n';
            if (instrumentDb) sqlite3_close(instrumentDb);
            exit(-1);
        }

        const char* createSql =
            "CREATE TABLE IF NOT EXISTS instruments ("
            "tradingsymbol TEXT PRIMARY KEY,"
            "name TEXT,"
            "instrumentToken INTEGER NOT NULL,"
            "exchange TEXT,"
            "instrumentType TEXT,"
            "segment TEXT"
            ");";

        char* dbError = nullptr;
        if (sqlite3_exec(instrumentDb, createSql, nullptr, nullptr, &dbError) != SQLITE_OK) {
            std::cerr << "Failed to initialize instruments database: "
                      << (dbError ? dbError : "unknown") << '\n';
            sqlite3_free(dbError);
            sqlite3_close(instrumentDb);
            exit(-1);
        }

        sqlite3_stmt* countStmt = nullptr;
        int instrumentCount = 0;
        if (sqlite3_prepare_v2(instrumentDb,
                               "SELECT COUNT(*) FROM instruments", -1,
                               &countStmt, nullptr) == SQLITE_OK) {
            if (sqlite3_step(countStmt) == SQLITE_ROW) {
                instrumentCount = sqlite3_column_int(countStmt, 0);
                std::cout << "Instrument count is: " << instrumentCount << "\n";
                exit(0);
            }
        }
        sqlite3_finalize(countStmt);

        if (instrumentCount == 0) {
            instruments = Kite.getInstruments("");

            const char* upsertSql =
                "INSERT INTO instruments "
                "(tradingsymbol, name, instrumentToken, exchange, instrumentType, segment) "
                "VALUES (?, ?, ?, ?, ?, ?) "
                "ON CONFLICT(tradingsymbol) DO UPDATE SET "
                "name=excluded.name, instrumentToken=excluded.instrumentToken, "
                "exchange=excluded.exchange, instrumentType=excluded.instrumentType, "
                "segment=excluded.segment;";

            sqlite3_stmt* upsertStmt = nullptr;
            bool saved = false;
            size_t savedCount = 0;

            if (sqlite3_prepare_v2(instrumentDb, upsertSql, -1, &upsertStmt, nullptr) == SQLITE_OK) {
                for (const auto& inst : instruments) {
                    sqlite3_bind_text(upsertStmt, 1, inst.tradingsymbol.c_str(), -1, SQLITE_TRANSIENT);
                    sqlite3_bind_text(upsertStmt, 2, inst.name.c_str(), -1, SQLITE_TRANSIENT);
                    sqlite3_bind_int64(upsertStmt, 3, inst.instrumentToken);
                    sqlite3_bind_text(upsertStmt, 4, inst.exchange.c_str(), -1, SQLITE_TRANSIENT);
                    sqlite3_bind_text(upsertStmt, 5, inst.instrumentType.c_str(), -1, SQLITE_TRANSIENT);
                    sqlite3_bind_text(upsertStmt, 6, inst.segment.c_str(), -1, SQLITE_TRANSIENT);

                    if (sqlite3_step(upsertStmt) == SQLITE_DONE) {
                        ++savedCount;
                        saved = true;
                    } else {
                        std::cerr << "Failed to save instrument: "
                                  << inst.tradingsymbol << '\n';
                    }
                    sqlite3_reset(upsertStmt);
                    sqlite3_clear_bindings(upsertStmt);
                }
            } else {
                std::cerr << "Failed to prepare instrument insert: "
                          << sqlite3_errmsg(instrumentDb) << '\n';
            }
            sqlite3_finalize(upsertStmt);

            cout << "Total number of instruments saved to database: " << savedCount << "\n";
            if (!saved) {
                sqlite3_close(instrumentDb);
                cout << "Error saving instruments to SQLite. Quitting\n";
                exit(-1);
            }
        }

        // stockids.clear();

        sqlite3_stmt* lookupStmt = nullptr;
        if (sqlite3_prepare_v2(instrumentDb,
                               "SELECT instrumentToken FROM instruments WHERE tradingsymbol = ?",
                               -1, &lookupStmt, nullptr) != SQLITE_OK) {
            std::cerr << "Unable to prepare instrument lookup: "
                      << sqlite3_errmsg(instrumentDb) << '\n';
            sqlite3_close(instrumentDb);
            exit(-1);
        }

        for (const auto& symbol : cfg.stocks) {
            sqlite3_bind_text(lookupStmt, 1, symbol.c_str(), -1, SQLITE_TRANSIENT);
            if (sqlite3_step(lookupStmt) == SQLITE_ROW) {
                uint32_t token = static_cast<uint32_t>(sqlite3_column_int64(lookupStmt, 0));
                stockids.push_back(token);
                std::cout << "Found stock id: " << symbol << ", " << token << "\n";
            }
            sqlite3_reset(lookupStmt);
            sqlite3_clear_bindings(lookupStmt);
        }
        sqlite3_finalize(lookupStmt);
        sqlite3_close(instrumentDb);

        if (stockids.empty()) {
            cout << "Unable to process instruments. Quitting\n";
            exit(-1);
        }
        cout << "Stock IDs matched: " << stockids.size() << "\n";

        auto [from_str, to_str] = get_historical_range(cfg.lookback_days);

        std::cout << "Trying to get operational data\n";

        sqlite3* stocksDb = nullptr;
        if (sqlite3_open("stocks.db", &stocksDb) != SQLITE_OK) {
            std::cerr << "Failed to open stocks database: "
                      << (stocksDb ? sqlite3_errmsg(stocksDb) : "unknown") << '\n';
            if (stocksDb) sqlite3_close(stocksDb);
            exit(-1);
        }
        
        std::cout << "[DEBUG] Stocks database opened successfully\n";

        const char* stocksSchema =
            "CREATE TABLE IF NOT EXISTS historical_data ("
            "symbol TEXT NOT NULL, interval TEXT NOT NULL, datetime TEXT NOT NULL,"
            "open REAL, high REAL, low REAL, close REAL, volume REAL, oi REAL,"
            "rsi REAL, ema2 REAL, ema5 REAL, ema20 REAL, sma20 REAL,"
            "macd REAL, macd_signal REAL, vwap REAL, avwap REAL,"
            "PRIMARY KEY(symbol, interval, datetime));";
        if (sqlite3_exec(stocksDb, stocksSchema, nullptr, nullptr, &dbError) != SQLITE_OK) {
            std::cerr << "Failed to initialize stocks database: "
                      << (dbError ? dbError : "unknown") << '\n';
            sqlite3_free(dbError);
            sqlite3_close(stocksDb);
            exit(-1);
        }

        std::cout << "[DEBUG] Stocks database initialized\n";

        int count=0;

        // LOG: Starting matched-stock processing loop.
        std::cout << "[DEBUG] Starting processing of " << stockids.size() << " matched stock(s)\n";
        for(uint32_t i: stockids) {
            // LOG: Moving to the next stock and instrument token.
            std::cout << "[DEBUG] Stock " << count << " of " << stockids.size()
                      << ": symbol=" << cfg.stocks[count] << ", token=" << i << '\n';
            
            stock temp;
            temp.name=nse+":"+cfg.stocks[count];

            for(string intv: cfg.intervals) {

                // LOG: Process this interval for the current stock.
                std::cout << "[DEBUG] " << temp.name << " interval " << intv << " started\n";
                interval tempint;
                tempint.name=intv;

                sqlite3_stmt* readStmt = nullptr;
                const char* readSql =
                    "SELECT datetime,open,high,low,close,volume,oi,rsi,ema2,ema5,ema20,sma20,"
                    "macd,macd_signal,vwap,avwap FROM historical_data "
                    "WHERE symbol=? AND interval=? ORDER BY datetime";
                if (sqlite3_prepare_v2(stocksDb, readSql, -1, &readStmt, nullptr) != SQLITE_OK) {
                    // LOG: Cache lookup statement failed to prepare.
                    std::cerr << "[DEBUG] Unable to prepare cache lookup for " << temp.name
                              << " " << intv << ': ' << sqlite3_errmsg(stocksDb) << '\n';
                    sqlite3_close(stocksDb);
                    exit(-1);
                }
                // LOG: Bind the stock symbol and interval to the cache lookup.
                sqlite3_bind_text(readStmt, 1, temp.name.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_text(readStmt, 2, intv.c_str(), -1, SQLITE_TRANSIENT);
                // LOG: Reading cached historical data from stocks.db.
                size_t cachedRows = 0;
                while (sqlite3_step(readStmt) == SQLITE_ROW) {
                    kc::historicalData bar{};
                    const auto* datetime = sqlite3_column_text(readStmt, 0);
                    bar.datetime = datetime ? reinterpret_cast<const char*>(datetime) : "";
                    bar.open = sqlite3_column_double(readStmt, 1);
                    bar.high = sqlite3_column_double(readStmt, 2);
                    bar.low = sqlite3_column_double(readStmt, 3);
                    bar.close = sqlite3_column_double(readStmt, 4);
                    bar.volume = sqlite3_column_int64(readStmt, 5);
                    bar.OI = sqlite3_column_int64(readStmt, 6);
                    tempint.histdata.push_back(bar);
                    tempint.rsi.push_back(sqlite3_column_double(readStmt, 7));
                    tempint.ema2.push_back(sqlite3_column_double(readStmt, 8));
                    tempint.ema5.push_back(sqlite3_column_double(readStmt, 9));
                    tempint.ema20.push_back(sqlite3_column_double(readStmt, 10));
                    tempint.sma20.push_back(sqlite3_column_double(readStmt, 11));
                    tempint.macd.push_back(sqlite3_column_double(readStmt, 12));
                    tempint.macd_signal.push_back(sqlite3_column_double(readStmt, 13));
                    tempint.vwap.push_back(sqlite3_column_double(readStmt, 14));
                    tempint.avwap.push_back(sqlite3_column_double(readStmt, 15));
                    ++cachedRows;
                }
                // LOG: Finished reading cache rows and finalizing the lookup statement.
                sqlite3_finalize(readStmt);
                std::cout << "[DEBUG] Cache read complete: symbol=" << temp.name
                          << ", interval=" << intv << ", rows=" << cachedRows << '\n';

                if (tempint.histdata.empty()) {
                    // LOG: Cache miss; fetch historical data from Kite
                    std::cout << "[DEBUG] Fetching " << temp.name << " " << intv
                              << " historical data\n";
                    tempint.histdata=Kite.getHistoricalData(kc::historicalDataParams().InstrumentToken(i).From(from_str).To(to_str).Interval(intv));
                    
                    // LOG: Kite fetch completed; report fetched row count
                    std::cout << "[DEBUG] Kite fetch complete: symbol=" << temp.name
                              << ", interval=" << intv
                              << ", rows=" << tempint.histdata.size() << '\n';
                    
                              // LOG: Begin indicator calculation for the fetched data.
                    std::cout << "[DEBUG] Calculating indicators for " << temp.name
                              << " " << intv << '\n';
                    
                    if(!calculateindicators(tempint)) {
                        // LOG: Indicator calculation failed and processing will exit.
                        std::cout << "[DEBUG] Indicator calculation failed: symbol=" << temp.name
                                  << ", interval=" << intv << '\n';
                        cout << "Failed to calculate indicators. Quitting\n";
                        sqlite3_close(stocksDb);
                        exit(-1);
                    }

                    std::cout << "[DEBUG] Indicator calculation complete for " << temp.name
                              << " " << '\n';

                    sqlite3_stmt* writeStmt = nullptr;
                    const char* writeSql =
                        "INSERT OR REPLACE INTO historical_data "
                        "(symbol,interval,datetime,open,high,low,close,volume,oi,rsi,ema2,ema5,ema20,sma20,macd,macd_signal,vwap,avwap) "
                        "VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)";
                    if (sqlite3_prepare_v2(stocksDb, writeSql, -1, &writeStmt, nullptr) != SQLITE_OK) {
                        // LOG: Database insert statement could not be prepared.
                        std::cout << "[DEBUG] Unable to prepare cache insert for " << temp.name
                                  << " " << intv << ": " << sqlite3_errmsg(stocksDb) << '\n';
                        sqlite3_close(stocksDb);
                        exit(-1);
                    }
                    
                    // LOG: Write fetched rows and indicators to stocks.db.
                    for (size_t row = 0; row < tempint.histdata.size(); ++row) {
                        const auto& bar = tempint.histdata[row];
                        auto valueAt = [row](const std::vector<double>& values) {
                            return row < values.size() ? values[row] : 0.0;
                        };
                        sqlite3_bind_text(writeStmt, 1, temp.name.c_str(), -1, SQLITE_TRANSIENT);
                        sqlite3_bind_text(writeStmt, 2, intv.c_str(), -1, SQLITE_TRANSIENT);
                        sqlite3_bind_text(writeStmt, 3, bar.datetime.c_str(), -1, SQLITE_TRANSIENT);
                        sqlite3_bind_double(writeStmt, 4, bar.open);
                        sqlite3_bind_double(writeStmt, 5, bar.high);
                        sqlite3_bind_double(writeStmt, 6, bar.low);
                        sqlite3_bind_double(writeStmt, 7, bar.close);
                        sqlite3_bind_double(writeStmt, 8, bar.volume);
                        sqlite3_bind_double(writeStmt, 9, bar.OI);
                        sqlite3_bind_double(writeStmt, 10, valueAt(tempint.rsi));
                        sqlite3_bind_double(writeStmt, 11, valueAt(tempint.ema2));
                        sqlite3_bind_double(writeStmt, 12, valueAt(tempint.ema5));
                        sqlite3_bind_double(writeStmt, 13, valueAt(tempint.ema20));
                        sqlite3_bind_double(writeStmt, 14, valueAt(tempint.sma20));
                        sqlite3_bind_double(writeStmt, 15, valueAt(tempint.macd));
                        sqlite3_bind_double(writeStmt, 16, valueAt(tempint.macd_signal));
                        sqlite3_bind_double(writeStmt, 17, valueAt(tempint.vwap));
                        sqlite3_bind_double(writeStmt, 18, valueAt(tempint.avwap));
                        if (sqlite3_step(writeStmt) != SQLITE_DONE) {
                            // LOG: A single cache row failed to save.
                            std::cerr << "[DEBUG] Failed to save cache row " << row
                                      << " for " << temp.name << " " << intv
                                      << ": " << sqlite3_errmsg(stocksDb) << '\n';
                        }
                        sqlite3_reset(writeStmt);
                        sqlite3_clear_bindings(writeStmt);
                    }
                    sqlite3_finalize(writeStmt);
                    // LOG: Database cache write completed.
                    std::cout << "[DEBUG] Saved " << tempint.histdata.size()
                              << " rows for " << temp.name << " " << intv << " to stocks.db\n";
                }
                temp.intervals.push_back(tempint);
                // LOG: Interval processing completed.
                std::cout << "[DEBUG] " << temp.name << " interval " << intv
                          << " completed with " << tempint.histdata.size() << " rows\n";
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

            // LOG: Stock processing completed and stock will be added to memory.
            std::cerr << "[DEBUG] Completed processing " << temp.name
                      << " with " << temp.intervals.size() << " interval(s); adding to stock list\n";
            stocks.push_back(temp);
             
        }
        
        // LOG: All stock processing completed and the stock count is known.
        std::cout << "[DEBUG] Stock processing complete: loaded_stocks=" << stocks.size() << '\n';
        std::cout << "Done processing stocks\n";
        
        sqlite3_close(stocksDb);

        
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
        // LOG: Analyzer initialization state is now set.
        std::cerr << "[DEBUG] Analyzer initialized; starting stock filtering\n";

        // LOG: Run filter 0 before starting the worker thread.
        if(!filterstocks(0)) {
            // LOG: No stocks passed the first filtering stage.
            std::cerr << "[DEBUG] Filter 0 returned no qualifying stocks\n";
            std::cout << "Couldnt find any decent stocks. Look harder!\n";
        } else {
            // LOG: Filtering completed successfully.
            std::cerr << "[DEBUG] Filter 0 completed successfully\n";
        }

        // LOG: Start the analyzer worker thread.
        running=true;
        // LOG: Worker thread creation will begin now.
        std::cerr << "[DEBUG] Starting analyzer worker thread\n";
        worker=std::thread(&Analyzer::run,this);

        // LOG: Initialization completed and recorded.
        log(trader::LogLevel::info, "initialized analyzer\n");
        count++;
    }

    void stop() {

        // LOG: Stop requested; shut down TA-Lib.
        std::cerr << "[DEBUG] Stopping analyzer\n";
        TA_Shutdown();

        // LOG: Mark the worker loop as stopped.
        running = false;
        if (worker.joinable()) {
            // LOG: Join the analyzer worker thread.
            std::cerr << "[DEBUG] Joining analyzer worker thread\n";
            worker.join();
        } else {
            // LOG: No worker thread was available to join.
            std::cerr << "[DEBUG] Analyzer worker thread is not joinable\n";
        }
    }

    int filterstocks(std::any filterids) {
        
        int filterid = std::any_cast<int>(filterids);
        // LOG: Begin filtering stocks.
        std::cerr << "[DEBUG] Filtering " << stocks.size()
                  << " stock(s) with filter ID " << filterid << '\n';
        std::cout << "Filtering stocks with filter ID: " << filterid << "\n";

//        for(int filterid: ids) {

        if(true) {
            // LOG: Iterate through each stock for the selected filter.
            for(stock temp: stocks) {
                // LOG: Evaluate the current stock.
                std::cerr << "[DEBUG] Applying filter " << filterid
                          << " to " << temp.name << '\n';

                switch (filterid) {
                    case 0: {
                        try {
                            int64_t vol = getTotalVolume(std::vector<string>{temp.name});
                            // LOG: Volume lookup completed for this stock.
                            std::cerr << "[DEBUG] Volume for " << temp.name
                                      << "=" << vol << '\n';
                            if (!temp.intervals.empty()) {
                                if(!temp.intervals.front().rsi.empty() && filters::rsicheck(vol, temp.intervals.front().rsi.back()) 
                                    && filters::macd(temp.intervals.front().macd.back(), temp.intervals.front().macd_signal.back())
                                    // && filters::vwapema200emacrossoverema5andema20(temp.intervals[1].histdata.back().close,temp.intervals[1].vwap.back(), temp.intervals[1].ema200.back(), temp.intervals[1].ema20.back())
                                ) {
                                    // LOG: Stock passed filter 0.
                                    std::cerr << "[DEBUG] " << temp.name << " passed filter 0\n";
                                    std::cout << temp.name << " passed the all the filters\n";
                                } else {
                                    // LOG: Stock did not pass filter 0.
                                    std::cerr << "[DEBUG] " << temp.name << " did not pass filter 0\n";
                                    std::cout << temp.name << " did not pass the filter\n";
                                }
                            }
                        }
                        catch (kc::libException& e) {
                            // LOG: Volume lookup failed for this stock.
                            std::cerr << "Error fetching volume for " << temp.name << ": " << e.what() << "\n";
                        } 
                        break;
                    }
                    case 1: {
                        // LOG: Filter 1 is currently unimplemented.
                        std::cerr << "[DEBUG] Filter 1 requested for " << temp.name
                                  << " but no checks are implemented\n";
                        break;
                    }
                    case 2: {
                        // LOG: Filter 2 is currently unimplemented.
                        std::cerr << "[DEBUG] Filter 2 requested for " << temp.name
                                  << " but no checks are implemented\n";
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

        vector<double> rsi;
        vector<double> ema2;
        vector<double> ema5;
        vector<double> ema20;
        vector<double> sma20;
        vector<double> macd;
        vector<double> macd_signal;
        vector<double> vwap;
        vector<double> avwap;
        vector<double> bullinger_upper;
        vector<double> bullinger_lower;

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
        if (n == 0) return false;
        int beg = 0, nb = 0;

        // cout << "Closes size: " << closes.size() << "\n";
        
    // 1. EMA(2), EMA(5), EMA(20)
        std::vector<double> ema2_out(closes.size(), 0.0);
        temp.ema2.assign(closes.size(), 0.0);
        TA_EMA(0, n - 1, closes.data(), 2, &beg, &nb, ema2_out.data());
        for (int j = 0; j < nb; ++j) temp.ema2[beg + j] = ema2_out[j];

        std::vector<double> ema5_out(closes.size(), 0.0);
        temp.ema5.assign(closes.size(), 0.0);
        TA_EMA(0, n - 1, closes.data(), 5, &beg, &nb, ema5_out.data());
        for (int j = 0; j < nb; ++j) temp.ema5[beg + j] = ema5_out[j];

        std::vector<double> ema20_out(closes.size(), 0.0);
        temp.ema20.assign(closes.size(), 0.0);
        TA_EMA(0, n - 1, closes.data(), 20, &beg, &nb, ema20_out.data());
        for (int j = 0; j < nb; ++j) temp.ema20[beg + j] = ema20_out[j];

        temp.sma20.assign(closes.size(), 0.0);
        for (size_t j = 19; j < closes.size(); ++j) {
            double sum = 0.0;
            for (size_t k = j - 19; k <= j; ++k) sum += closes[k];
            temp.sma20[j] = sum / 20.0;
        }

        // if(temp.vwap) temp.vwap= indicators::vwap(temp.histdata);
        // if(temp.avwap) temp.avwap= indicators::avwap_from_datetime(temp.histdata);

        // 2. RSI(14)
        std::vector<double> rsi14_out(closes.size(), 0.0);
        temp.rsi.assign(closes.size(), 0.0);
        TA_RSI(0, n - 1, closes.data(), 14, &beg, &nb, rsi14_out.data());
        for (int j = 0; j < nb; ++j) temp.rsi[beg + j] = rsi14_out[j];

        temp.macd=indicators::calculate_macd(temp.histdata, 12, 26);
        temp.macd_signal=indicators::calculate_macd_signal(temp.macd, 9);

        temp.vwap = indicators::vwap(temp.histdata);

        temp.avwap = indicators::avwap_from_index(temp.histdata, 0);

        temp.bullinger_upper = indicators::bollinger_upper(temp.histdata, 20, 2);
        temp.bullinger_lower = indicators::bollinger_lower(temp.histdata, 20, 2);


        // std::cout << temp.histdata[last].datetime << " | Close: " << temp.histdata[last].close << " | EMA20: " << temp.ema20 << " | EMA5: " << temp.ema5 << " | RSI14: " << temp.rsi << " | Sig: " << " | VWAP: "  << temp.vwap.back() << " | AVWAP: " << temp.avwap.back() << '\n';
        
        if(temp.rsi.empty() || temp.rsi.back()<1) return false;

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

    bool saveinstruments(InstrumentDatabase& database) {
        if (instruments.empty()) {
            return false;
        }

        bool success = true;
        size_t saved = 0;
        for (const auto& inst : instruments) {
            if (!database.upsertInstrument(inst.tradingsymbol, inst.name,
                                           static_cast<uint32_t>(inst.instrumentToken),
                                           inst.exchange, inst.instrumentType,
                                           inst.segment)) {
                success = false;
                continue;
            }
            ++saved;
        }

        cout << "Total number of instruments saved to database: " << saved << "\n";
        return success && saved > 0;
    }

    bool processinstruments(InstrumentDatabase& database) {
        stockids.clear();
        size_t successcount = 0;

        for (const auto& symbol : cfg.stocks) {
            uint32_t token = 0;
            if (!database.findInstrumentToken(symbol, token) || token == 0) {
                continue;
            }
            stockids.push_back(token);
            std::cout << "Found stock id: " << symbol << ", " << token << "\n";
            ++successcount;
        }

        if (successcount == 0) {
            return false;
        }
        cout << "Stock IDs matched: " << stockids.size() << "\n";
        return true;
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