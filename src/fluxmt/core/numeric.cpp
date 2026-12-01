#include "fluxmt/core/numeric.hpp"

// std
#include <algorithm>
#include <charconv>
#include <limits>
#include <system_error>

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

    ers::Result<ers::u64> magnitude(const flux::numeric_t& number, int scale) {
        using flux::EReadError;

        if (number.type != flux::ENumericType::Finite) {
            return ers::make_error(EReadError::OutOfRange, "{} is not a finite number",
                flux::to_text(number));
        }

        if (scale < 0) {
            return ers::make_error(EReadError::OutOfRange, "scale {} is negative",
                scale);
        }


        std::string_view digits = number.digits;

        if (digits == "0")
            return ers::u64 { 0 };


        std::string joined;

        if (scale >= number.scale) {
            auto extra = static_cast<size_t>(scale - number.scale);

            if (extra > 19) {
                return ers::make_error(EReadError::OutOfRange, "{} does not fit 64 bits",
                    flux::to_text(number));
            }

            joined = digits;
            joined.append(extra, '0');
        } else {
            auto drop = static_cast<size_t>(number.scale - scale);

            if (digits.size() <= drop || digits.substr(digits.size() - drop).find_first_not_of('0') != std::string_view::npos) {
                return ers::make_error(EReadError::OutOfRange, "{} has digits beyond scale {}",
                    flux::to_text(number), scale);
            }

            joined = digits.substr(0, digits.size() - drop);
        }


        ers::u64 result = 0;
        auto [end, code] = std::from_chars(joined.data(), joined.data() + joined.size(), result);

        if (code != std::errc {}) {
            return ers::make_error(EReadError::OutOfRange, "{} does not fit 64 bits",
                flux::to_text(number));
        }

        return result;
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

ers::Result<ers::i64> flux::impl::try_i64(const numeric_t& number, int scale) {
    auto units = ERS_TRY(magnitude(number, scale));
    constexpr auto limit = static_cast<ers::u64>(std::numeric_limits<ers::i64>::max());

    if (!number.negative) {
        if (units > limit) {
            return ers::make_error(EReadError::OutOfRange, "{} does not fit i64",
                to_text(number));
        }

        return static_cast<ers::i64>(units);
    }

    if (units > limit + 1) {
        return ers::make_error(EReadError::OutOfRange, "{} does not fit i64",
            to_text(number));
    }

    return static_cast<ers::i64>(0 - units);
}

ers::Result<ers::u64> flux::impl::try_u64(const numeric_t& number, int scale) {
    if (number.negative) {
        return ers::make_error(EReadError::OutOfRange, "{} is negative",
            to_text(number));
    }

    return magnitude(number, scale);
}

ers::Result<ers::f64> flux::impl::try_f64(const numeric_t& number) {
    if (number.type == ENumericType::NaN)
        return std::numeric_limits<ers::f64>::quiet_NaN();

    if (number.type == ENumericType::Infinity)
        return std::numeric_limits<ers::f64>::infinity() * (number.negative ? -1 : 1);

    return ers::try_number<ers::f64>(to_text(number));
}


// Specializations -------------------------------------------------------------

flux::Value flux::ext::value_traits<flux::numeric_t>::to_value(const numeric_t& number) {
    return custom_value_t {
        .type = std::string(impl::numeric_type),
        .text = to_text(number),
    };
}

ers::Result<flux::numeric_t> flux::ext::value_traits<flux::numeric_t>::from_value(const Value& value) {
    auto parse = [](std::string_view text) -> ers::Result<numeric_t> {
        if (auto number = maybe_numeric(text))
            return *number;

        return ers::make_error(EReadError::TypeMismatch, "wanted numeric, got string '{}'",
            text);
    };


    if (const auto* custom = value.get_if<custom_value_t>(); custom && custom->type == impl::numeric_type)
        return parse(custom->text);

    if (const auto* text = value.get_if<std::string>())
        return parse(*text);

    if (const auto* number = value.get_if<ers::i64>())
        return to_numeric(*number);

    if (const auto* number = value.get_if<ers::u64>())
        return to_numeric(*number);

    if (value.is_null())
        return ers::make_error(EReadError::NullValue, "wanted numeric, got null");


    return ers::make_error(EReadError::TypeMismatch, "wanted numeric got value of another type");
}
