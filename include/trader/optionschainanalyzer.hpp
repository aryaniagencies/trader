#pragma once

#include <cmath>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace trader {

enum class OptionContractType { Call, Put };

struct OptionContract {
	std::string underlying;
	std::string expiration; // YYYY-MM-DD
	OptionContractType type = OptionContractType::Call;
	double strike = 0.0;
	double bid = 0.0;
	double ask = 0.0;
	unsigned long volume = 0;
	unsigned long open_interest = 0;
};

struct OptionsChain {
	std::string underlying;
	std::string expiration;
	std::vector<OptionContract> contracts;
};

struct CheckResult {
	std::string name;
	bool passed = false;
	std::string message;
};

struct OptionsChainAnalysisResult {
	bool passed = false;
	std::vector<CheckResult> checks;
};

class OptionsChainAnalyzer {
public:
	explicit OptionsChainAnalyzer(unsigned long min_volume = 0,
								  unsigned long min_open_interest = 0)
		: min_volume_(min_volume), min_open_interest_(min_open_interest) {}

	OptionsChainAnalysisResult analyze(const OptionsChain& chain) const {
		OptionsChainAnalysisResult result;
		addCheck(result, "chain_not_empty", !chain.contracts.empty(),
				 "Options chain must contain at least one contract");
		addCheck(result, "underlying_present", !chain.underlying.empty(),
				 "Underlying symbol must be provided");
		addCheck(result, "expiration_present", !chain.expiration.empty(),
				 "Expiration must be provided");

		bool contracts_valid = !chain.contracts.empty();
		bool has_call = false;
		bool has_put = false;
		bool liquidity_ok = !chain.contracts.empty();
		std::set<std::pair<double, OptionContractType>> seen;

		for (const auto& contract : chain.contracts) {
			const bool quote_valid = std::isfinite(contract.bid) &&
									 std::isfinite(contract.ask) &&
									 contract.bid >= 0.0 && contract.ask >= contract.bid;
			const bool contract_valid =
				contract.underlying == chain.underlying &&
				contract.expiration == chain.expiration &&
				std::isfinite(contract.strike) && contract.strike > 0.0 &&
				quote_valid &&
				(contract.type == OptionContractType::Call || contract.type == OptionContractType::Put) &&
				seen.emplace(contract.strike, contract.type).second;
			contracts_valid = contracts_valid && contract_valid;
			has_call = has_call || contract.type == OptionContractType::Call;
			has_put = has_put || contract.type == OptionContractType::Put;
			liquidity_ok = liquidity_ok && contract.volume >= min_volume_ &&
						   contract.open_interest >= min_open_interest_;
		}

		addCheck(result, "contracts_valid", contracts_valid,
				 "Contracts must match the chain, have valid strikes and quotes, and be unique");
		addCheck(result, "calls_present", has_call, "Chain must include at least one call");
		addCheck(result, "puts_present", has_put, "Chain must include at least one put");
		addCheck(result, "liquidity", liquidity_ok,
				 "Every contract must meet the configured volume and open-interest minimums");

		result.passed = true;
		for (const auto& check : result.checks)
			result.passed = result.passed && check.passed;
		return result;
	}

private:
	static void addCheck(OptionsChainAnalysisResult& result, const std::string& name,
						 bool passed, const std::string& message) {
		result.checks.push_back({name, passed, passed ? "PASS: " + message : "FAIL: " + message});
	}

	unsigned long min_volume_;
	unsigned long min_open_interest_;
};

} // namespace trader
