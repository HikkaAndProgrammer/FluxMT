#include "fluxmt/core/numeric.hpp"

// std
#include <algorithm>
#include <charconv>
#include <expected>
#include <limits>
#include <string>
#include <system_error>
#include <utility>

// ers
#include <erslib/core/convert/number.hpp>
#include <erslib/core/stdlib/ctype.hpp>


// Details ---------------------------------------------------------------------

namespace {
    constexpr int max_scale = 16383;
    constexpr size_t max_digits = 131072 + 16383;

    std::string_view strip_leading_zeros(std::string_view digits) {
        auto first = digits.find_first_not_of('0');
        return first == std::string_view::npos
            ? std::string_view("0")
            : digits.substr(first);
    }

    auto numeric_failure(const flux::numeric_t& number, std::string_view what) {
        return [&number, what] {
            return ers::make_error(flux::EReadError::OutOfRange, "{} {}",
                flux::to_text(number), what);
        };
    }


    template<typename OnError, typename Then>
    flux::impl::failure_result_t<OnError> with_magnitude(const flux::numeric_t& number, int scale, OnError&& on_error, Then&& then) {
        if (number.type != flux::ENumericType::Finite)
            return on_error(numeric_failure(number, "is not a finite number"));

        if (scale < 0) {
            return on_error([scale] {
                return ers::make_error(flux::EReadError::OutOfRange, "scale {} is negative",
                    scale);
            });
        }


        std::string_view digits = number.digits;

        if (digits == "0")
            return then(ers::u64 { 0 });


        std::string joined;

        if (scale >= number.scale) {
            auto extra = static_cast<size_t>(scale - number.scale);

            if (extra > 19)
                return on_error(numeric_failure(number, "does not fit 64 bits"));

            joined = digits;
            joined.append(extra, '0');
        } else {
            auto drop = static_cast<size_t>(number.scale - scale);

            if (digits.size() <= drop || digits.substr(digits.size() - drop).find_first_not_of('0') != std::string_view::npos) {
                return on_error([&number, scale] {
                    return ers::make_error(flux::EReadError::OutOfRange, "{} has digits beyond scale {}",
                        flux::to_text(number), scale);
                });
            }

            joined = digits.substr(0, digits.size() - drop);
        }


        ers::u64 result = 0;
        auto [end, code] = std::from_chars(joined.data(), joined.data() + joined.size(), result);

        if (code != std::errc {})
            return on_error(numeric_failure(number, "does not fit 64 bits"));

        return then(result);
    }


    template<typename OnError>
    flux::impl::failure_result_t<OnError> convert_i64(const flux::numeric_t& number, int scale, OnError&& on_error) {
        return with_magnitude(number, scale, on_error, [&](ers::u64 units) -> flux::impl::failure_result_t<OnError> {
            constexpr auto limit = static_cast<ers::u64>(std::numeric_limits<ers::i64>::max());

            if (units > limit + (number.negative ? 1 : 0))
                return on_error(numeric_failure(number, "does not fit i64"));

            return number.negative
                ? static_cast<ers::i64>(0 - units)
                : static_cast<ers::i64>(units);
        });
    }

    template<typename OnError>
    flux::impl::failure_result_t<OnError> convert_u64(const flux::numeric_t& number, int scale, OnError&& on_error) {
        if (number.negative)
            return on_error(numeric_failure(number, "is negative"));

        return with_magnitude(number, scale, on_error, [](ers::u64 units) -> flux::impl::failure_result_t<OnError> {
            return units;
        });
    }

    template<typename OnError>
    flux::impl::failure_result_t<OnError> convert_f64(const flux::numeric_t& number, OnError&& on_error) {
        if (number.type == flux::ENumericType::NaN)
            return std::numeric_limits<ers::f64>::quiet_NaN();

        if (number.type == flux::ENumericType::Infinity)
            return std::numeric_limits<ers::f64>::infinity() * (number.negative ? -1 : 1);


        auto text = flux::to_text(number);

        if (auto converted = ers::maybe_number<ers::f64>(text))
            return *converted;

        return on_error([&text] {
            return ers::try_number<ers::f64>(text).extract_error();
        });
    }
}


// Implementation --------------------------------------------------------------

// To numeric

ers::maybe<flux::numeric_t> flux::impl::maybe_numeric(std::string_view text) {
    numeric_t out;

    if (text == "NaN") {
        out.type = ENumericType::NaN;
        return out;
    }

    if (text.ends_with("Infinity")) {
        out.type = ENumericType::Infinity;

        if (text.size() == 8)
            out.negative = false;
        else if (text.size() == 9) {
            if (text.starts_with('+'))
                out.negative = false;
            else if (text.starts_with('-'))
                out.negative = true;
            else
                return ers::none;
        } else
            return ers::none;

        return out;
    }


    bool negative = false;

    if (!text.empty() && (text.front() == '+' || text.front() == '-')) {
        negative = text.front() == '-';
        text.remove_prefix(1);
    }


    auto dot = text.find('.');
    auto whole = text.substr(0, dot);
    auto fraction = dot == std::string_view::npos
        ? std::string_view()
        : text.substr(dot + 1);

    if (whole.empty() && fraction.empty())
        return ers::none;

    if (!std::ranges::all_of(whole, ers::is_digit) || !std::ranges::all_of(fraction, ers::is_digit))
        return ers::none;

    if (fraction.size() > max_scale || whole.size() + fraction.size() > max_digits)
        return ers::none;


    std::string joined(whole);
    joined += fraction;

    out.digits = std::string(strip_leading_zeros(joined));
    out.scale = static_cast<int>(fraction.size());
    out.negative = negative && out.digits != "0";

    return out;
}

flux::numeric_t flux::impl::to_numeric(ers::i64 units, int scale) {
    auto unsigned_units = static_cast<ers::u64>(units);

    auto out = to_numeric(units < 0 ? 0 - unsigned_units : unsigned_units, scale);
    out.negative = units < 0;

    return out;
}

flux::numeric_t flux::impl::to_numeric(ers::u64 units, int scale) {
    numeric_t out;

    out.digits = std::to_string(units);
    out.scale = scale;

    return out;
}


// From numeric

std::string flux::impl::to_text(const numeric_t& number) {
    if (number.type == ENumericType::NaN)
        return "NaN";
    else if (number.type == ENumericType::Infinity) {
        return number.negative
            ? "-Infinity"
            : "Infinity";
    }


    std::string digits = number.digits;
    auto scale = static_cast<size_t>(number.scale);

    if (digits.size() <= scale)
        digits.insert(0, scale + 1 - digits.size(), '0');


    std::string out;

    if (number.negative)
        out += '-';

    out.append(digits, 0, digits.size() - scale);

    if (scale > 0) {
        out += '.';
        out.append(digits, digits.size() - scale, scale);
    }

    return out;
}

ers::i64 flux::impl::to_i64(const numeric_t& number, int scale) {
    return convert_i64(number, scale, [](IsFailure auto&& failure) -> ers::i64 {
        throw ers::make_conversion_error(failure().to_string());
    });
}

ers::Result<ers::i64> flux::impl::try_i64(const numeric_t& number, int scale) {
    return convert_i64(number, scale, [](IsFailure auto&& failure) -> ers::Result<ers::i64> {
        return failure();
    });
}

ers::maybe<ers::i64> flux::impl::maybe_i64(const numeric_t& number, int scale) {
    return convert_i64(number, scale, [](IsFailure auto&&) -> ers::maybe<ers::i64> {
        return ers::none;
    });
}


ers::u64 flux::impl::to_u64(const numeric_t& number, int scale) {
    return convert_u64(number, scale, [](IsFailure auto&& failure) -> ers::u64 {
        throw ers::make_conversion_error(failure().to_string());
    });
}

ers::Result<ers::u64> flux::impl::try_u64(const numeric_t& number, int scale) {
    return convert_u64(number, scale, [](IsFailure auto&& failure) -> ers::Result<ers::u64> {
        return failure();
    });
}

ers::maybe<ers::u64> flux::impl::maybe_u64(const numeric_t& number, int scale) {
    return convert_u64(number, scale, [](IsFailure auto&&) -> ers::maybe<ers::u64> {
        return ers::none;
    });
}


ers::f64 flux::impl::to_f64(const numeric_t& number) {
    return convert_f64(number, [](IsFailure auto&& failure) -> ers::f64 {
        throw ers::make_conversion_error(failure().to_string());
    });
}

ers::Result<ers::f64> flux::impl::try_f64(const numeric_t& number) {
    return convert_f64(number, [](IsFailure auto&& failure) -> ers::Result<ers::f64> {
        return failure();
    });
}

ers::maybe<ers::f64> flux::impl::maybe_f64(const numeric_t& number) {
    return convert_f64(number, [](IsFailure auto&&) -> ers::maybe<ers::f64> {
        return ers::none;
    });
}


// Traits

flux::Value flux::impl::encode_numeric(const numeric_t& number) {
    return custom_value_t {
        .type = std::string(numeric_type),
        .text = to_text(number),
    };
}

flux::impl::decoded_t<flux::numeric_t> flux::impl::decode_numeric(const Value& value) {
    const std::string* text = value.get_if<std::string>();

    if (const auto* custom = value.get_if<custom_value_t>(); custom && custom->type == numeric_type)
        text = &custom->text;

    if (text) {
        if (auto number = maybe_numeric(*text))
            return std::move(*number);

        return std::unexpected(mismatch("numeric", value));
    }

    if (const auto* number = value.get_if<ers::i64>())
        return to_numeric(*number);

    if (const auto* number = value.get_if<ers::u64>())
        return to_numeric(*number);

    return std::unexpected(mismatch("numeric", value));
}
