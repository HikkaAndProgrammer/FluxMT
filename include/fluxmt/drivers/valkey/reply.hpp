#pragma once

// std
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// ers
#include <erslib/core/type/general.hpp>
#include <erslib/core/type/result.hpp>

// fluxmt
#include <fluxmt/core/read/query_result.hpp>
#include <fluxmt/core/result_traits.hpp>
#include <fluxmt/core/value.hpp>
#include <fluxmt/core/value_traits.hpp>
#include <fluxmt/drivers/valkey/read.hpp>

// export
#include <fluxmt/export.hpp>


// Details ---------------------------------------------------------------------

namespace flux::impl::valkey {
    enum class EReplyShape : ers::u8 {
        Scalar,
        Column,
        Row,
        Hash,
    };

    struct reply_t {
        Value value;
        EReplyShape shape = EReplyShape::Scalar;
        std::vector<std::string> names;
    };


    FLUXMT_EXPORT reply_t make_reply(Value value, EReplyShape shape);
    FLUXMT_EXPORT reply_t make_reply(Value value, std::string_view command);

    inline QueryResult<reply_t> with_shape(QueryResult<reply_t> result, EReplyShape shape) {
        return QueryResult(make_reply(std::move(result).native().value, shape));
    }
}


// Specializations -------------------------------------------------------------

template<>
struct FLUXMT_EXPORT flux::ext::result_traits<flux::impl::valkey::reply_t> {
    using reply = impl::valkey::reply_t;
    using shape = impl::valkey::EReplyShape;


    static size_t row_count(const reply& result) noexcept;

    static size_t column_count(const reply& result) noexcept;

    static std::string_view column_name(const reply& result, size_t column) noexcept;

    static ers::Result<Value> cell(const reply& result, size_t row, size_t column);

    static bool columns_known(const reply& result) noexcept;

    template<typename T>
    static ers::Result<T> try_decode_cell(const reply& result, size_t row, size_t column) {
        return impl::valkey::read_scalar_with<T>(cell_ref(result, row, column), impl::result_on_failure<T> {});
    }


private:
    static const impl::value_array_t& items(const reply& result) noexcept;

    static const Value& cell_ref(const reply& result, size_t row, size_t column) noexcept;
};
