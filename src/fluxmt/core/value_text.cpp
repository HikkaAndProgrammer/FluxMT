#include "fluxmt/core/value_text.hpp"

// std
#include <chrono>
#include <format>
#include <string>

// ers
#include <erslib/core/convert/pg_time.hpp>


// Implementation --------------------------------------------------------------

std::string flux::impl::date_to_text(const ers::date_t& value) {
    return std::format("{:%F}", value);
}

std::string flux::impl::timestamp_to_text(const ers::timestamp_t& value) {
    return std::format("{:%F %T}", std::chrono::floor<std::chrono::microseconds>(value));
}

std::string flux::impl::uuid_to_text(const ers::uuid& value) {
    return ers::uuid_to_string(value);
}


ers::maybe<ers::date_t> flux::impl::date_from_text(std::string_view text) {
    const auto day = ers::date_from_iso8601(text);

    if (!day)
        return ers::none;

    return *day;
}

ers::maybe<ers::timestamp_t> flux::impl::timestamp_from_text(std::string_view text) {
    auto moment = ers::timestamp_from_iso8601(text, false);

    if (!moment)
        return ers::none;

    return *moment;
}

ers::maybe<ers::uuid> flux::impl::uuid_from_text(std::string_view text) {
    return ers::maybe_uuid_from_string(text);
}
