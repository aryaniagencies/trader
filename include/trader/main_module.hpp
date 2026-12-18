#pragma once

#include <any>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace trader {

enum class MainCommand : std::uint8_t {
    start_cluster = 1,
    stop_server = 2,
    filter_stocks = 4,
    place_order = 5,
};

struct MainRequest {
    MainCommand command;
    std::any payload;
    std::optional<std::size_t> trader_index;
};

int dispatch_main_request(const MainRequest& request);

} // namespace trader
