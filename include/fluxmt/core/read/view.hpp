#pragma once

// std
#include <cstddef>
#include <memory>
#include <ranges>
#include <type_traits>
#include <utility>

// ers
#include <erslib/core/type/maybe.hpp>
#include <erslib/core/type/result.hpp>

// fluxmt
#include <fluxmt/core/read/row.hpp>
#include <fluxmt/core/result_traits.hpp>


// Details ---------------------------------------------------------------------

namespace flux::impl {
    template<typename T, typename Holder, bool Try>
    struct row_at_fn {
        Holder holder;
        ers::maybe<row_state_t<T>> state;


        auto operator()(size_t row) const {
            auto item = try_read_row<T>(*holder, row, *state);

            if constexpr (Try)
                return item;
            else
                return std::move(item).or_throw();
        }
    };

    template<typename T, typename Holder, bool Try>
    using row_view_t = std::ranges::transform_view<
        std::ranges::iota_view<size_t, size_t>,
        row_at_fn<T, Holder, Try>
    >;

    template<typename R>
    using borrowed_result_t = const R*;

    template<typename R>
    using owned_result_t = std::shared_ptr<const R>;


    template<HasRowReader T, bool Try, typename Holder>
    ers::Result<row_view_t<T, Holder, Try>> try_make_view(Holder holder) {
        const auto& result = *holder;
        using R = std::remove_cvref_t<decltype(result)>;

        auto rows = static_cast<size_t>(ext::result_traits<R>::row_count(result));
        ers::maybe<row_state_t<T>> state;

        if (rows != 0 || columns_are_known(result))
            state = ERS_TRY(try_prepare_row<T>(result));

        return row_view_t<T, Holder, Try>(
            std::views::iota(size_t { 0 }, rows),
            row_at_fn<T, Holder, Try> {
                std::move(holder),
                std::move(state)
            }
        );
    }

    template<HasRowReader T, bool Try, HasResultTraits R>
    ers::Result<row_view_t<T, owned_result_t<R>, Try>> try_own_view(R result) {
        return try_make_view<T, Try>(std::make_shared<const R>(std::move(result)));
    }
}


// Implementation --------------------------------------------------------------

namespace flux::impl {
    template<HasRowReader T>
    struct try_read_view_fn {
        template<HasResultTraits R>
        ers::Result<row_view_t<T, borrowed_result_t<R>, true>> operator()(const R& result) const {
            return try_make_view<T, true>(&result);
        }

        template<typename R>
            requires (!std::is_lvalue_reference_v<R>)
        void operator()(R&&) const = delete;
    };

    template<HasRowReader T>
    struct read_view_fn {
        template<HasResultTraits R>
        row_view_t<T, borrowed_result_t<R>, false> operator()(const R& result) const {
            return try_make_view<T, false>(&result).or_throw();
        }

        template<typename R>
            requires (!std::is_lvalue_reference_v<R>)
        void operator()(R&&) const = delete;
    };

    template<HasRowReader T>
    inline constexpr try_read_view_fn<T> try_read_view {};

    template<HasRowReader T>
    inline constexpr read_view_fn<T> read_view {};
}


// Exports ---------------------------------------------------------------------

namespace flux {
    using impl::try_read_view;
    using impl::read_view;
}
