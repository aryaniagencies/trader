#pragma once

#include <cmath>
#include <cstddef>
#include <limits>
#include <string>
#include <vector>

namespace filters {

    bool vwapema200emacrossoverema5andema20(
        double dailyClose,
        double dailyVwap,
        double dailyEma200,
        double dailyEma5,
        double dailyEma20,
        double prevDayEma5,
        double prevDayEma20
    ) {
        const bool aboveVwap      = dailyClose > dailyVwap;
        const bool aboveEma200    = dailyClose > dailyEma200;
        const bool ema5AboveEma20 = dailyEma5 > dailyEma20;
        const bool prevEma5LeEma20  = prevDayEma5 <= prevDayEma20;

        return aboveVwap && aboveEma200 && ema5AboveEma20 && prevEma5LeEma20;
    }

    bool rsicheck(int volume, double rsi) {

        if(volume>50000 && rsi>71) {
            cout << "Stock passed with a volume of " << volume << " and RSI of " << rsi << "\n";
            return true;}

        return false;

    }

    bool macd(double macd, double signal) {

        if(macd>signal) {
            cout << "MACD passed with a value of " << macd << " and signal of " << signal << "\n";
            return true;
        }

        return false;

    }   
}