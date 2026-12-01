#pragma once

// std
#include <string>
#include <string_view>

// ers
#include <erslib/core/type/general.hpp>
#include <erslib/core/type/maybe.hpp>
#include <erslib/core/type/result.hpp>

// fluxmt
#include <fluxmt/core/read/error_code.hpp>
#include <fluxmt/core/value.hpp>
#include <fluxmt/core/value_traits.hpp>

// export
#include <fluxmt/export.hpp>


// Implementation --------------------------------------------------------------

namespace flux::impl {
    inline constexpr std::string_view numeric_type = "numeric";

    enum class ENumericType : ers::u8 {
        Finite,
        NaN,
        Infinity,
    };

    struct numeric_t {
        std::string digits = "0";
        int scale = 0;
        bool negative = false;
        ENumericType type = ENumericType::Finite;

        bool operator==(const numeric_t&) const = default;
    };


    FLUXMT_EXPORT ers::maybe<numeric_t> maybe_numeric(std::string_view text);
    FLUXMT_EXPORT numeric_t to_numeric(ers::i64 units, int scale = 0);
    FLUXMT_EXPORT numeric_t to_numeric(ers::u64 units, int scale = 0);

    FLUXMT_EXPORT std::string to_text(const numeric_t& number);

    FLUXMT_EXPORT ers::i64 to_i64(const numeric_t& number, int scale = 0);
    FLUXMT_EXPORT ers::Result<ers::i64> try_i64(const numeric_t& number, int scale = 0);
    FLUXMT_EXPORT ers::maybe<ers::i64> maybe_i64(const numeric_t& number, int scale = 0);

    FLUXMT_EXPORT ers::u64 to_u64(const numeric_t& number, int scale = 0);
    FLUXMT_EXPORT ers::Result<ers::u64> try_u64(const numeric_t& number, int scale = 0);
    FLUXMT_EXPORT ers::maybe<ers::u64> maybe_u64(const numeric_t& number, int scale = 0);

    FLUXMT_EXPORT ers::f64 to_f64(const numeric_t& number);
    FLUXMT_EXPORT ers::Result<ers::f64> try_f64(const numeric_t& number);
    FLUXMT_EXPORT ers::maybe<ers::f64> maybe_f64(const numeric_t& number);


    FLUXMT_EXPORT Value encode_numeric(const numeric_t& number);
    FLUXMT_EXPORT decoded_t<numeric_t> decode_numeric(const Value& value);
}


// Specializations -------------------------------------------------------------

template<>
struct flux::ext::value_traits<flux::impl::numeric_t> : value_codec<impl::numeric_t, value_traits<impl::numeric_t>> {
    template<typename OnError>
    static impl::failure_result_t<OnError> encode_with(const impl::numeric_t& number, OnError&&) {
        return impl::encode_numeric(number);
    }

    template<typename OnError>
    static impl::failure_result_t<OnError> decode_with(const Value& value, OnError&& on_error) {
        return impl::resolve(impl::decode_numeric(value), on_error);
    }
};


// Exports ---------------------------------------------------------------------

namespace flux {
    using impl::ENumericType;
    using impl::numeric_t;

    using impl::to_numeric;
    using impl::maybe_numeric;

    using impl::to_text;

    using impl::to_i64;
    using impl::try_i64;
    using impl::maybe_i64;

    using impl::to_u64;
    using impl::try_u64;
    using impl::maybe_u64;

    using impl::to_f64;
    using impl::try_f64;
    using impl::maybe_f64;
}
