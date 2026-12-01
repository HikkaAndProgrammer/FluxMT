#include "fluxmt/core/text.hpp"

// std
#include <chrono>
#include <format>
#include <string>

// ers
#include <erslib/core/convert/pg_time.hpp>


// Implementation --------------------------------------------------------------

std::string flux::impl::to_text(const ers::date_t& value) {
    return std::format("{:%F}", value);
}

std::string flux::impl::to_text(const ers::timestamp_t& value) {
    return std::format("{:%F %T}", std::chrono::floor<std::chrono::microseconds>(value));
}
