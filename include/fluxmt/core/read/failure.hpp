#pragma once

// std
#include <expected>
#include <string_view>

// ers
#include <erslib/core/type/result.hpp>

// fluxmt
#include <fluxmt/core/read/error_code.hpp>
#include <fluxmt/core/value.hpp>

// export
#include <fluxmt/export.hpp>


namespace flux::impl {
    FLUXMT_EXPORT std::string_view type_name(const Value& value) noexcept;

    struct FLUXMT_EXPORT read_failure_t {
        EReadError code;
        std::string_view wanted;
        const Value& got;


        ers::Diagnostic operator()() const;
    };


    template<typename T>
    using decoded_t = std::expected<T, read_failure_t>;
}


namespace flux::impl {
    FLUXMT_EXPORT read_failure_t mismatch(std::string_view wanted, const Value& got) noexcept;
    FLUXMT_EXPORT read_failure_t out_of_range(std::string_view wanted, const Value& got) noexcept;
}
