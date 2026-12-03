#pragma once

// std
#include <concepts>
#include <cstddef>
#include <string_view>
#include <utility>

// ers
#include <erslib/core/type/maybe.hpp>
#include <erslib/core/type/result.hpp>

// fluxmt
#include <fluxmt/core/read/all.hpp>
#include <fluxmt/core/read/one.hpp>
#include <fluxmt/core/read/optional.hpp>
#include <fluxmt/core/read/row.hpp>
#include <fluxmt/core/read/rows/map.hpp>
#include <fluxmt/core/read/view.hpp>
#include <fluxmt/core/result_traits.hpp>
#include <fluxmt/core/value.hpp>


// Details ---------------------------------------------------------------------

namespace flux::impl {
    template<typename T>
    struct maybe_row {
        static constexpr bool present = false;
    };

    template<typename T>
    struct maybe_row<ers::maybe<T>> {
        static constexpr bool present = true;
        using type = T;
    };


    template<typename T>
    concept IsOptionalRow = maybe_row<T>::present && HasRowReader<typename maybe_row<T>::type>;

    template<typename T>
    concept IsReadContainer = IsRowContainer<T>
        && !maybe_row<T>::present
        && !IsStringMap<T>
        && !std::convertible_to<T, std::string_view>
        && !std::same_as<T, value_bytes_t>;

    template<typename T>
    concept IsReadable = IsOptionalRow<T> || IsReadContainer<T> || HasRowReader<T>;
}


// Implementation --------------------------------------------------------------

namespace flux::impl {
    template<typename R>
    class QueryResult {
    public:
        using native_type = R;


        explicit QueryResult(R native) :
            _native(std::move(native)) {
        }


        R& native() & noexcept { return _native; }
        const R& native() const& noexcept { return _native; }
        R&& native() && noexcept { return std::move(_native); }

        size_t row_count() const {
            return static_cast<size_t>(ext::result_traits<R>::row_count(_native));
        }

        bool empty() const {
            return row_count() == 0;
        }


        template<IsReadable T>
        T read() const {
            if constexpr (IsOptionalRow<T>)
                return read_optional<typename maybe_row<T>::type>(_native);
            else if constexpr (IsReadContainer<T>)
                return read_all<T>(_native);
            else
                return read_one<T>(_native);
        }

        template<IsReadable T>
        ers::Result<T> try_read() const {
            if constexpr (IsOptionalRow<T>)
                return try_read_optional<typename maybe_row<T>::type>(_native);
            else if constexpr (IsReadContainer<T>)
                return try_read_all<T>(_native);
            else
                return try_read_one<T>(_native);
        }


        template<HasRowReader T>
        T one() const {
            return read_one<T>(_native);
        }

        template<HasRowReader T>
        ers::Result<T> try_one() const {
            return try_read_one<T>(_native);
        }


        template<HasRowReader T>
        ers::maybe<T> maybe() const {
            return read_optional<T>(_native);
        }

        template<HasRowReader T>
        ers::Result<ers::maybe<T>> try_maybe() const {
            return try_read_optional<T>(_native);
        }


        template<IsRowContainer C>
        C all() const {
            return read_all<C>(_native);
        }

        template<IsRowContainer C>
        ers::Result<C> try_all() const {
            return try_read_all<C>(_native);
        }


        template<HasRowReader T>
        auto view() const& {
            return read_view<T>(_native);
        }

        template<HasRowReader T>
        auto view() && {
            return try_own_view<T, false>(std::move(_native)).or_throw();
        }

        template<HasRowReader T>
        auto try_view() const& {
            return try_read_view<T>(_native);
        }

        template<HasRowReader T>
        auto try_view() && {
            return try_own_view<T, true>(std::move(_native));
        }


    private:
        R _native;
    };
}


// Specializations -------------------------------------------------------------

template<typename R>
    requires flux::impl::HasResultTraits<R>
struct flux::ext::result_traits<flux::impl::QueryResult<R>> {
    using inner = result_traits<R>;
    using type = impl::QueryResult<R>;


    static size_t row_count(const type& result) {
        return inner::row_count(result.native());
    }

    static size_t column_count(const type& result) {
        return inner::column_count(result.native());
    }

    static std::string_view column_name(const type& result, size_t column) {
        return inner::column_name(result.native(), column);
    }

    static ers::Result<Value> cell(const type& result, size_t row, size_t column) {
        return inner::cell(result.native(), row, column);
    }


    template<typename T>
        requires impl::HasCellDecoder<R, T>
    static ers::Result<T> try_decode_cell(const type& result, size_t row, size_t column) {
        return inner::template try_decode_cell<T>(result.native(), row, column);
    }

    static bool columns_known(const type& result) requires impl::HasKnownColumns<R> {
        return inner::columns_known(result.native());
    }
};


// Exports ---------------------------------------------------------------------

namespace flux {
    using impl::QueryResult;
}
