#include "fluxmt/drivers/psql/cell.hpp"

// std
#include <charconv>
#include <cstddef>
#include <string>
#include <system_error>
#include <utility>

// ers
#include <erslib/core/convert/pg_time.hpp>
#include <erslib/core/type/diagnostic.hpp>
#include <erslib/core/type/uuid.hpp>

// fluxmt
#include <fluxmt/core/numeric.hpp>
#include <fluxmt/core/read/error_code.hpp>


// Details ---------------------------------------------------------------------

namespace {
    using flux::Value;


    // Types

    constexpr ers::u32 oid_bool = 16;
    constexpr ers::u32 oid_bytea = 17;
    constexpr ers::u32 oid_int8 = 20;
    constexpr ers::u32 oid_int2 = 21;
    constexpr ers::u32 oid_int4 = 23;
    constexpr ers::u32 oid_oid = 26;
    constexpr ers::u32 oid_json = 114;
    constexpr ers::u32 oid_float4 = 700;
    constexpr ers::u32 oid_float8 = 701;
    constexpr ers::u32 oid_date = 1082;
    constexpr ers::u32 oid_timestamp = 1114;
    constexpr ers::u32 oid_timestamptz = 1184;
    constexpr ers::u32 oid_numeric = 1700;
    constexpr ers::u32 oid_uuid = 2950;
    constexpr ers::u32 oid_jsonb = 3802;

    struct array_type_t {
        ers::u32 array;
        ers::u32 element;
    };

    constexpr array_type_t array_types[] = {
        { 1000, oid_bool },
        { 1001, oid_bytea },
        { 1005, oid_int2 },
        { 1007, oid_int4 },
        { 1016, oid_int8 },
        { 1028, oid_oid },
        { 1021, oid_float4 },
        { 1022, oid_float8 },
        { 1009, 25 },
        { 1014, 1042 },
        { 1015, 1043 },
        { 1182, oid_date },
        { 1115, oid_timestamp },
        { 1185, oid_timestamptz },
        { 1231, oid_numeric },
        { 2951, oid_uuid },
        { 199, oid_json },
        { 3807, oid_jsonb },
    };


    // Errors

    ers::Diagnostic malformed(std::string_view wanted, std::string_view text) {
        constexpr size_t limit = 64;

        if (text.size() > limit) {
            return ers::make_error(flux::EReadError::MalformedCell, "cannot read {} from '{}...'",
                wanted, text.substr(0, limit));
        }

        return ers::make_error(flux::EReadError::MalformedCell, "cannot read {} from '{}'",
            wanted, text);
    }


    // Scalars

    template<typename T>
    ers::Result<Value> number(std::string_view text, std::string_view wanted) {
        T out {};
        const char* last = text.data() + text.size();
        auto [end, code] = std::from_chars(text.data(), last, out);

        if (code != std::errc {} || end != last)
            return malformed(wanted, text);

        return Value(out);
    }

    int hex_digit(char c) {
        if (c >= '0' && c <= '9')
            return c - '0';

        if (c >= 'a' && c <= 'f')
            return c - 'a' + 10;

        if (c >= 'A' && c <= 'F')
            return c - 'A' + 10;

        return -1;
    }

    ers::Result<Value> bytes(std::string_view text) {
        if (!text.starts_with("\\x") || text.size() % 2 != 0)
            return malformed("bytea", text);

        flux::value_bytes_t out;
        out.reserve((text.size() - 2) / 2);

        for (size_t i = 2; i < text.size(); i += 2) {
            int high = hex_digit(text[i]);
            int low = hex_digit(text[i + 1]);

            if (high < 0 || low < 0)
                return malformed("bytea", text);

            out.push_back(static_cast<std::byte>(high * 16 + low));
        }

        return Value(std::move(out));
    }

    ers::Result<Value> decode_scalar(ers::u32 type, std::string_view text) {
        switch (type) {
            case oid_bool:
                if (text == "t")
                    return Value(true);

                if (text == "f")
                    return Value(false);

                return malformed("boolean", text);

            case oid_bytea:
                return bytes(text);

            case oid_int2:
            case oid_int4:
            case oid_int8:
            case oid_oid:
                return number<ers::i64>(text, "integer");

            case oid_float4:
            case oid_float8:
                return number<ers::f64>(text, "float");

            case oid_date:
                if (auto day = ers::maybe_date(text))
                    return Value(*day);

                return malformed("date", text);

            case oid_timestamp:
                if (auto moment = ers::maybe_timestamp(text, false))
                    return Value(*moment);

                return malformed("timestamp", text);

            case oid_timestamptz:
                if (auto moment = ers::maybe_timestamp(text))
                    return Value(*moment);

                return malformed("timestamptz", text);

            case oid_numeric:
                if (auto digits = flux::impl::maybe_numeric(text))
                    return flux::impl::encode_numeric(*digits);

                return malformed("numeric", text);

            case oid_uuid:
                if (auto id = ers::maybe_uuid(text))
                    return Value(*id);

                return malformed("uuid", text);

            case oid_json:
                return Value(flux::custom_value_t { .type = "json", .text = std::string(text) });

            case oid_jsonb:
                return Value(flux::custom_value_t { .type = "jsonb", .text = std::string(text) });

            default:
                return Value(std::string(text));
        }
    }


    // Arrays

    ers::Result<Value> decode_array(std::string_view text, ers::u32 element) {
        if (text.starts_with('['))
            return Value(std::string(text));

        if (text.size() < 2 || text.front() != '{' || text.back() != '}')
            return malformed("array", text);

        std::string_view body = text.substr(1, text.size() - 2);
        flux::value_array_t items;

        if (body.empty())
            return Value(std::move(items));

        if (body.front() == '{')
            return Value(std::string(text));


        size_t i = 0;

        while (true) {
            std::string item;
            bool quoted = body[i] == '"';

            if (quoted) {
                for (++i; ; ++i) {
                    if (i >= body.size())
                        return malformed("array", text);

                    if (body[i] == '"') {
                        ++i;
                        break;
                    }

                    if (body[i] == '\\' && ++i >= body.size())
                        return malformed("array", text);

                    item += body[i];
                }
            } else {
                size_t end = body.find(',', i);
                end = end == std::string_view::npos ? body.size() : end;

                item = body.substr(i, end - i);
                i = end;
            }

            if (!quoted && item == "NULL")
                items.emplace_back();
            else
                items.push_back(ERS_TRY(flux::impl::psql::decode_cell(element, item)));

            if (i == body.size())
                break;

            if (body[i] != ',' || ++i == body.size())
                return malformed("array", text);
        }

        return Value(std::move(items));
    }
}


// Implementation --------------------------------------------------------------

ers::Result<flux::Value> flux::impl::psql::decode_cell(ers::u32 type, std::string_view text) {
    for (const auto& known : array_types) {
        if (known.array == type)
            return decode_array(text, known.element);
    }

    return decode_scalar(type, text);
}
