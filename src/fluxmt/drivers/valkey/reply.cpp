#include "fluxmt/drivers/valkey/reply.hpp"

// std
#include <algorithm>
#include <cctype>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <vector>


// Details ---------------------------------------------------------------------

namespace {
    std::string upper(std::string_view text) {
        std::string out(text);

        std::ranges::transform(out, out.begin(), [](unsigned char c) {
            return static_cast<char>(std::toupper(c));
        });

        return out;
    }

    bool one_of(std::string_view name, std::initializer_list<std::string_view> names) {
        return std::ranges::find(names, name) != names.end();
    }

    flux::impl::valkey::EReplyShape shape_of(std::string_view command) {
        using flux::impl::valkey::EReplyShape;


        const auto name = upper(command);

        if (name == "HGETALL")
            return EReplyShape::Hash;

        if (one_of(name, { "MGET", "HMGET", "TIME", "SCAN", "SSCAN", "HSCAN", "ZSCAN" }))
            return EReplyShape::Row;

        return EReplyShape::Scalar;
    }
}


// Implementation --------------------------------------------------------------

// Details

flux::impl::valkey::reply_t flux::impl::valkey::make_reply(Value value, EReplyShape shape) {
    reply_t out;
    const auto* items = value.get_if<value_array_t>();

    if (!items) {
        out.shape = EReplyShape::Scalar;
    } else if (shape == EReplyShape::Scalar) {
        out.shape = EReplyShape::Column;
    } else if (shape == EReplyShape::Hash) {
        out.shape = EReplyShape::Row;

        if (items->size() % 2 == 0) {
            std::vector<std::string> names;
            names.reserve(items->size() / 2);

            for (size_t i = 0; i < items->size(); i += 2) {
                const auto* key = (*items)[i].get_if<std::string>();

                if (!key)
                    break;

                names.push_back(*key);
            }

            if (names.size() == items->size() / 2) {
                out.shape = EReplyShape::Hash;
                out.names = std::move(names);
            }
        }
    } else {
        out.shape = shape;
    }

    out.value = std::move(value);
    return out;
}

flux::impl::valkey::reply_t flux::impl::valkey::make_reply(Value value, std::string_view command) {
    return make_reply(std::move(value), shape_of(command));
}


// Traits

size_t flux::ext::result_traits<flux::impl::valkey::reply_t>::row_count(const reply& result) noexcept {
    switch (result.shape) {
        case shape::Scalar:
            return result.value.is_null() ? 0 : 1;

        case shape::Column:
            return items(result).size();

        case shape::Row:
        case shape::Hash:
            return items(result).empty() ? 0 : 1;
    }

    std::unreachable();
}

size_t flux::ext::result_traits<flux::impl::valkey::reply_t>::column_count(const reply& result) noexcept {
    switch (result.shape) {
        case shape::Scalar:
        case shape::Column:
            return 1;

        case shape::Row:
            return items(result).size();

        case shape::Hash:
            return items(result).size() / 2;
    }

    std::unreachable();
}

std::string_view flux::ext::result_traits<flux::impl::valkey::reply_t>::column_name(const reply& result, size_t column) noexcept {
    switch (result.shape) {
        case shape::Scalar:
        case shape::Column:
            return "value";

        case shape::Row:
            return {};

        case shape::Hash:
            return result.names[column];
    }

    return {};
}

ers::Result<flux::Value> flux::ext::result_traits<flux::impl::valkey::reply_t>::cell(const reply& result, size_t row, size_t column) {
    return cell_ref(result, row, column);
}

bool flux::ext::result_traits<flux::impl::valkey::reply_t>::columns_known(const reply& result) noexcept {
    return result.shape == shape::Scalar
        || result.shape == shape::Column
        || !items(result).empty();
}

const flux::value_array_t& flux::ext::result_traits<flux::impl::valkey::reply_t>::items(const reply& result) noexcept {
    return *result.value.get_if<value_array_t>();
}

const flux::Value& flux::ext::result_traits<flux::impl::valkey::reply_t>::cell_ref(const reply& result, size_t row, size_t column) noexcept {
    switch (result.shape) {
        case shape::Column:
            return items(result)[row];

        case shape::Row:
            return items(result)[column];

        case shape::Hash:
            return items(result)[column * 2 + 1];

        default:
            break;
    }

    return result.value;
}
