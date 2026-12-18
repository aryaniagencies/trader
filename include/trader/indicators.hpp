#pragma once

#include <cmath>
#include <cstddef>
#include <limits>
#include <string>
#include <vector>

namespace indicators {

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

struct MACDPoint {
    double macd = kNaN;
    double signal = kNaN;
    double histogram = kNaN;
};

// 2. Relative Strength Index (RSI - Wilder's Smoothing, default period = 14)
inline std::vector<double> rsi(
    const std::vector<kiteconnect::historicalData>& candles,
    std::size_t period = 14) {
    std::vector<double> out(candles.size(), kNaN);
    if (period == 0 || candles.size() <= period) return out;

    double gain_sum = 0.0;
    double loss_sum = 0.0;
    for (std::size_t i = 1; i <= period; ++i) {
        double diff = candles[i].close - candles[i - 1].close;
        if (diff >= 0.0) gain_sum += diff;
        else loss_sum -= diff;
    }

    double avg_gain = gain_sum / static_cast<double>(period);
    double avg_loss = loss_sum / static_cast<double>(period);

    auto calc = [](double g, double l) {
        if (l == 0.0) return (g == 0.0) ? 50.0 : 100.0;
        double rs = g / l;
        return 100.0 - (100.0 / (1.0 + rs));
    };

    out[period] = calc(avg_gain, avg_loss);

    for (std::size_t i = period + 1; i < candles.size(); ++i) {
        double diff = candles[i].close - candles[i - 1].close;
        double gain = (diff > 0.0) ? diff : 0.0;
        double loss = (diff < 0.0) ? -diff : 0.0;

        avg_gain = (avg_gain * static_cast<double>(period - 1) + gain) / static_cast<double>(period);
        avg_loss = (avg_loss * static_cast<double>(period - 1) + loss) / static_cast<double>(period);
        out[i] = calc(avg_gain, avg_loss);
    }
    return out;
}

inline std::vector<double> ema(
    const std::vector<kiteconnect::historicalData>& candles,
    std::size_t period) {
    std::vector<double> out(candles.size(), kNaN);
    if (period == 0 || candles.empty()) return out;

    std::size_t start = 0;
    while (start < candles.size() && std::isnan(candles[start].close)) {
        ++start;
    }
    if (start + period > candles.size()) return out;

    double sum = 0.0;
    for (std::size_t i = start; i < start + period; ++i) {
        if (std::isnan(candles[i].close)) return out;
        sum += candles[i].close;
    }

    const double k = 2.0 / (static_cast<double>(period) + 1.0);
    double prev = sum / static_cast<double>(period);
    out[start + period - 1] = prev;

    for (std::size_t i = start + period; i < candles.size(); ++i) {
        if (std::isnan(candles[i].close)) {
            out[i] = prev;
            continue;
        }
        prev = (candles[i].close - prev) * k + prev;
        out[i] = prev;
    }
    return out;
}

inline std::vector<double> emafromcloses(const std::vector<double>& values, std::size_t period) {
    std::vector<double> out(values.size(), kNaN);
    if (period == 0 || values.empty()) return out;

    std::size_t start = 0;
    while (start < values.size() && std::isnan(values[start])) {
        ++start;
    }
    if (start + period > values.size()) return out;

    double sum = 0.0;
    for (std::size_t i = start; i < start + period; ++i) {
        if (std::isnan(values[i])) return out;
        sum += values[i];
    }

    const double k = 2.0 / (static_cast<double>(period) + 1.0);
    double prev = sum / static_cast<double>(period);
    out[start + period - 1] = prev;

    for (std::size_t i = start + period; i < values.size(); ++i) {
        if (std::isnan(values[i])) {
            out[i] = prev;
            continue;
        }
        prev = (values[i] - prev) * k + prev;
        out[i] = prev;
    }
    return out;
}

// Returns the latest SMA for the given window period, or std::nullopt
// if there aren't enough values yet.
 inline double calc_sma(const std::vector<kiteconnect::historicalData>& candles, int period) {
    if (period <= 0 || static_cast<int>(candles.size()) < period) {
        return -1;
    }

    const size_t p = static_cast<size_t>(period);
    double sum = 0.0;

    // Initial window: [0, p - 1]
    for (size_t i = 0; i < p; ++i) {
        sum += candles[i].close;
    }

    // Slide window forward: add incoming close, drop outgoing close
    for (size_t i = p; i < candles.size(); ++i) {
        sum += candles[i].close - candles[i - p].close;
    }

    return sum / static_cast<double>(p);
}

std::vector<double> calculate_macd(
    const std::vector<kiteconnect::historicalData>& candles,
    int fast_period = 12,
    int slow_period = 26
) {
    const double nan = std::numeric_limits<double>::quiet_NaN();
    std::vector<double> macd(candles.size(), nan);
    if (candles.empty() || fast_period <= 0 || slow_period <= 0) {
        return macd;
    }

    std::vector<double> closes;
    closes.reserve(candles.size());
    for (const auto& candle : candles) {
        closes.push_back(candle.close);
    }

    std::vector<double> fast_ema = ema(candles, fast_period);
    std::vector<double> slow_ema = ema(candles, slow_period);

    for (size_t i = 0; i < candles.size(); ++i) {
        if (!std::isnan(fast_ema[i]) && !std::isnan(slow_ema[i])) {
            macd[i] = fast_ema[i] - slow_ema[i];
        }
    }

    return macd;
}

std::vector<double> calculate_macd_signal(
    const std::vector<double>& macd,
    int signal_period = 9
) {
    const double nan = std::numeric_limits<double>::quiet_NaN();
    std::vector<double> signal(macd.size(), nan);
    if (macd.empty() || signal_period <= 0) {
        return signal;
    }

    size_t first_valid = 0;
    while (first_valid < macd.size() && std::isnan(macd[first_valid])) {
        ++first_valid;
    }

    const size_t valid_count = macd.size() - first_valid;
    if (valid_count < static_cast<size_t>(signal_period)) {
        return signal;
    }

    std::vector<double> valid_macd(macd.begin() + static_cast<long>(first_valid), macd.end());
    std::vector<double> valid_signal = emafromcloses(valid_macd, signal_period);

    for (size_t i = 0; i < valid_signal.size(); ++i) {
        signal[first_valid + i] = valid_signal[i];
    }

    return signal;
}

// Bollinger upper and lower bands, using a rolling close SMA and population standard deviation.
inline std::vector<double> bollinger_upper(
    const std::vector<kiteconnect::historicalData>& candles,
    std::size_t period = 20,
    double deviations = 2.0) {
    std::vector<double> out(candles.size(), kNaN);
    if (period == 0) return out;

    for (std::size_t i = period - 1; i < candles.size(); ++i) {
        double sum = 0.0;
        for (std::size_t j = i + 1 - period; j <= i; ++j) {
            if (std::isnan(candles[j].close)) {
                sum = kNaN;
                break;
            }
            sum += candles[j].close;
        }
        if (std::isnan(sum)) continue;

        const double mean = sum / static_cast<double>(period);
        double squared_diff_sum = 0.0;
        for (std::size_t j = i + 1 - period; j <= i; ++j) {
            const double diff = candles[j].close - mean;
            squared_diff_sum += diff * diff;
        }
        const double stddev = std::sqrt(squared_diff_sum / static_cast<double>(period));
        out[i] = mean + deviations * stddev;
    }
    return out;
}

inline std::vector<double> bollinger_lower(
    const std::vector<kiteconnect::historicalData>& candles,
    std::size_t period = 20,
    double deviations = 2.0) {
    std::vector<double> out(candles.size(), kNaN);
    if (period == 0) return out;

    for (std::size_t i = period - 1; i < candles.size(); ++i) {
        double sum = 0.0;
        for (std::size_t j = i + 1 - period; j <= i; ++j) {
            if (std::isnan(candles[j].close)) {
                sum = kNaN;
                break;
            }
            sum += candles[j].close;
        }
        if (std::isnan(sum)) continue;

        const double mean = sum / static_cast<double>(period);
        double squared_diff_sum = 0.0;
        for (std::size_t j = i + 1 - period; j <= i; ++j) {
            const double diff = candles[j].close - mean;
            squared_diff_sum += diff * diff;
        }
        const double stddev = std::sqrt(squared_diff_sum / static_cast<double>(period));
        out[i] = mean - deviations * stddev;
    }
    return out;
}


// 4. Session VWAP (resets automatically whenever YYYY-MM-DD changes)
// Note: requires intraday candles with volume > 0 (index symbols like NIFTY 50 have 0 volume).
inline std::vector<double> vwap(std::vector<kiteconnect::historicalData>& candles) {
    std::vector<double> out(candles.size(), kNaN);
    double cum_pv = 0.0;
    double cum_vol = 0.0;
    std::string current_day;

    for (std::size_t i = 0; i < candles.size(); ++i) {
        // Kite datetimes start with "YYYY-MM-DD..."
        std::string day = candles[i].datetime.size() >= 10
                              ? candles[i].datetime.substr(0, 10)
                              : "";
        if (day != current_day) {
            current_day = day;
            cum_pv = 0.0;
            cum_vol = 0.0;
        }

        double typical_price = (candles[i].high + candles[i].low + candles[i].close) / 3.0;
        double vol = static_cast<double>(candles[i].volume);
        cum_pv += typical_price * vol;
        cum_vol += vol;

        if (cum_vol > 0.0) {
            out[i] = cum_pv / cum_vol;
        }
    }
    return out;
}

// 5a. Anchored VWAP (AVWAP) starting from a specific candle index
inline std::vector<double> avwap_from_index(
    const std::vector<kiteconnect::historicalData>& candles,
    std::size_t anchor_idx) {
    std::vector<double> out(candles.size(), kNaN);
    if (anchor_idx >= candles.size()) return out;

    double cum_pv = 0.0;
    double cum_vol = 0.0;

    for (std::size_t i = anchor_idx; i < candles.size(); ++i) {
        double typical_price = (candles[i].high + candles[i].low + candles[i].close) / 3.0;
        double vol = static_cast<double>(candles[i].volume);
        cum_pv += typical_price * vol;
        cum_vol += vol;

        if (cum_vol > 0.0) {
            out[i] = cum_pv / cum_vol;
        }
    }
    return out;
}

// 5b. Anchored VWAP (AVWAP) starting from the first candle at/after an ISO datetime prefix
// Example anchor_ts: "2026-11-26T09:15:00" or "2026-11-26 09:15:00"
inline std::vector<double> avwap_from_datetime(
    const std::vector<kiteconnect::historicalData>& candles,
    const std::string& anchor_ts) {
    for (std::size_t i = 0; i < candles.size(); ++i) {
        if (candles[i].datetime >= anchor_ts) {
            return avwap_from_index(candles, i);
        }
    }
    return std::vector<double>(candles.size(), kNaN);
}

}

/* 
// Helper: EMA over an arbitrary series of doubles (skips leading NaNs)


// 3. MACD (default 12, 26, 9)
inline std::vector<MACDPoint> macd(
    const std::vector<kiteconnect::historicalData>& candles,
    std::size_t fast_period = 12,
    std::size_t slow_period = 26,
    std::size_t signal_period = 9) {
    std::vector<MACDPoint> out(candles.size());
    if (candles.empty() || fast_period == 0 || slow_period == 0 || signal_period == 0) {
        return out;
    }

    auto fast_ema = ema(candles, fast_period);
    auto slow_ema = ema(candles, slow_period);

    std::vector<double> macd_line(candles.size(), kNaN);
    for (std::size_t i = 0; i < candles.size(); ++i) {
        if (!std::isnan(fast_ema[i]) && !std::isnan(slow_ema[i])) {
            macd_line[i] = fast_ema[i] - slow_ema[i];
            out[i].macd = macd_line[i];
        }
    }
 
    auto signal_line = ema(candles, signal_period);
    for (std::size_t i = 0; i < candles.size(); ++i) {
        if (!std::isnan(signal_line[i])) {
            out[i].signal = signal_line[i];
            out[i].histogram = out[i].macd - signal_line[i];
        }
    }
    return out;
}

inline std::vector<double> ema_series(const std::vector<double>& values, std::size_t period) {
    std::vector<double> out(values.size(), kNaN);
    if (period == 0 || values.empty()) return out;

    // Find first non-NaN index
    std::size_t start = 0;
    while (start < values.size() && std::isnan(values[start])) {
        ++start;
    }
    if (start + period > values.size()) return out;

    double sum = 0.0;
    for (std::size_t i = start; i < start + period; ++i) {
        if (std::isnan(values[i])) return out;
        sum += values[i];
    }

    const double k = 2.0 / (static_cast<double>(period) + 1.0);
    double prev = sum / static_cast<double>(period);
    out[start + period - 1] = prev;

    for (std::size_t i = start + period; i < values.size(); ++i) {
        if (std::isnan(values[i])) {
            out[i] = prev;
            continue;
        }
        prev = (values[i] - prev) * k + prev;
        out[i] = prev;
    }
    return out;
}

// 1. Exponential Moving Average (EMA) on candle closes
inline std::vector<double> ema(
    const std::vector<kiteconnect::historicalData>& candles,
    std::size_t period) {
    std::vector<double> closes;
    closes.reserve(candles.size());
    for (const auto& c : candles) closes.push_back(c.close);
    return ema_series(closes, period);
}

std::vector<double> compute_ema(const std::vector<double>& values, int period) {
    const double nan = std::numeric_limits<double>::quiet_NaN();
    std::vector<double> ema(values.size(), nan);
    if (period <= 0 || static_cast<int>(values.size()) < period) {
        return ema;
    }

    const int start_idx = period - 1;
    double sum = 0.0;
    for (int i = 0; i < period; ++i) {
        if (std::isnan(values[i])) {
            return ema;
        }
        sum += values[i];
    }
}

*/