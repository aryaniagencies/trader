#include <trader/analyzer.hpp>

#include "trader/log.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <string>
#include <unordered_map>
#include <utility>

// std::int64_t unix_time_ms()
// {
//     return std::chrono::duration_cast<std::chrono::milliseconds>(
//                std::chrono::system_clock::now().time_since_epoch())
//         .count();
// }

// } namespace

// vector<double> Analyzer::calculate_sma(std::vector<kc::historicalData> df, int period) {
//     vector<double> sma = df.close.rolling(period).mean();
//     return sma;
// }
// // 
// vector<double> Analyzer::calculate_vwap(std::vector<kc::historicalData> df, int period) {
//     vector<double> typical_price = (df.high + df.low + df.close) / 3;
//     vector<double> cumulative_tp_volume = (typical_price * df.volume).cumsum();
//     vector<double> cumulative_volume = df.volume.cumsum();
//     vector<double> vwap = cumulative_tp_volume / cumulative_volume;
//     return vwap;
// }

// vector<string> Analyzer::calculate_rsi(std::vector<kc::historicalData> df, int period) {
//     vector<double> delta = df.close.diff();
//     vector<double> gain = delta.where(delta > 0, 0);
//     vector<double> loss = -delta.where(delta < 0, 0);

//     vector<double> avg_gain = gain.rolling(period).mean();
//     vector<double> avg_loss = loss.rolling(period).mean();

//     vector<double> rs = avg_gain / avg_loss;
//     vector<double> rsi = 100 - (100 / (1 + rs));

//     return rsi;
// }

// vector<string> Analyzer::calculate_macd(std::vector<kc::historicalData> df, int fast_period, int slow_period, int signal_period) {
//     vector<double> fast_ema = df.close.ewm(span=fast_period).mean();
//     vector<double> slow_ema = df.close.ewm(span=slow_period).mean();

//     vector<double> macd_line = fast_ema - slow_ema;
//     vector<double> signal_line = macd_line.ewm(span=signal_period).mean();

//     return {macd_line, signal_line};
// }

// vector<string> Analyzer::calculate_atr(std::vector<kc::historicalData> df, int period) {
//     vector<double> high_low = df.high - df.low;
//     vector<double> high_close = (df.high - df.close.shift()).abs();
//     vector<double> low_close = (df.low - df.close.shift()).abs();

//     vector<double> tr = max(high_low, max(high_close, low_close));
//     vector<double> atr = tr.rolling(period).mean();

//     return atr;
// // }

// AnalysisResult Analyzer::on_tick(const MarketTick& tick)
// {
//     if (!initialized_) {
//         return make_result({});
//     }
//     if (std::find(config_.symbols.begin(), config_.symbols.end(), tick.symbol) == config_.symbols.end()) {
//         return make_result({}, tick.timestamp_ms);
//     }
//     return make_result(business_logic_.evaluate_signals(tick), tick.timestamp_ms);
// }

// AnalysisResult Analyzer::on_bar(const Bar& bar)
// {
//     if (!initialized_) {
//         return make_result({});
//     }
//     if (std::find(config_.symbols.begin(), config_.symbols.end(), bar.symbol) == config_.symbols.end()) {
//         return make_result({}, bar.timestamp_ms);
//     }
//     return make_result(business_logic_.on_bar(bar), bar.timestamp_ms);
// }

// AnalysisResult Analyzer::on_timer(std::chrono::steady_clock::time_point now)
// {
//     if (!initialized_) {
//         return make_result({});
//     }
//     return make_result(business_logic_.on_timer(now));
// }

// bool Analyzer::candidate_in_scope(const AnalysisCandidate& candidate) const
// {
//     if (std::find(config_.symbols.begin(), config_.symbols.end(), candidate.symbol) != config_.symbols.end()) {
//         return true;
//     }
//     if (!candidate.underlying_symbol.empty() &&
//         std::find(config_.symbols.begin(), config_.symbols.end(), candidate.underlying_symbol) != config_.symbols.end()) {
//         return true;
//     }
//     return candidate.option_contract &&
//            std::find(config_.symbols.begin(), config_.symbols.end(),
//                      candidate.option_contract->underlying_symbol) != config_.symbols.end();
// }

// AnalysisResult Analyzer::make_result(std::vector<AnalysisCandidate> candidates, std::int64_t event_time_ms)
// {
//     const auto generated_at_ms = event_time_ms > 0 ? event_time_ms : unix_time_ms();
//     AnalysisResult result;
//     result.strategy_id = config_.strategy_id;
//     result.sequence = ++sequence_;
//     result.generated_at_ms = generated_at_ms;
//     result.candidates.reserve(candidates.size());
//     for (auto& candidate : candidates) {
//         if (candidate.exchange.empty() || candidate.symbol.empty() || candidate.lot_size <= 0 ||
//             candidate.target_quantity % candidate.lot_size != 0 || !std::isfinite(candidate.score) ||
//             !candidate_in_scope(candidate) ||
//             (candidate.order_type == OrderType::limit &&
//              (!std::isfinite(candidate.limit_price) || candidate.limit_price <= 0.0))) {
//             log(LogLevel::warning, "Analyzer discarded malformed or out-of-scope candidate");
//             continue;
//         }
//         if (candidate.instrument_kind == InstrumentKind::option) {
//             if (!candidate.option_contract || candidate.option_contract->symbol != candidate.symbol ||
//                 candidate.option_contract->exchange != candidate.exchange ||
//                 candidate.option_contract->lot_size != candidate.lot_size) {
//                 log(LogLevel::warning, "Analyzer discarded option candidate with mismatched contract metadata");
//                 continue;
//             }
//         }
//         if (candidate.expires_at_ms == 0) {
//             candidate.expires_at_ms = generated_at_ms + config_.analysis_candidate_ttl_ms;
//         }
//         if (candidate.expires_at_ms <= generated_at_ms) {
//             log(LogLevel::warning, "Analyzer discarded already-expired candidate");
//             continue;
//         }
//         result.candidates.push_back(std::move(candidate));
//     }
//     return result;
// }
