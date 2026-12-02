#pragma once

// std
#include <cstddef>
#include <optional>
#include <tuple>
#include <utility>

// ers
#include <erslib/core/type/diagnostic.hpp>
#include <erslib/core/type/result.hpp>

// fluxmt
#include <fluxmt/core/read/error_code.hpp>
#include <fluxmt/core/read/row.hpp>
#include <fluxmt/core/result_traits.hpp>


// Details ---------------------------------------------------------------------

namespace flux::impl {
    template<typename Tuple>
    struct positional_reader {
        struct state {};

        static constexpr size_t arity = std::tuple_size_v<Tuple>;


        template<HasResultTraits R>
        static ers::Result<state> prepare(const R& result) {
            if (auto columns = static_cast<size_t>(ext::result_traits<R>::column_count(result)); columns != arity) {
                return ers::make_error(EReadError::ShapeMismatch, "a tuple row needs {} columns, result has {}",
                    arity, columns);
            }

            return state {};
        }

        template<HasResultTraits R>
        static ers::Result<Tuple> read(const R& result, size_t row, const state&) {
            return read_items(result, row, std::make_index_sequence<arity> {});
        }


    private:
        template<HasResultTraits R, size_t... I>
        static ers::Result<Tuple> read_items(const R& result, size_t row, std::index_sequence<I...>) {
            Tuple out {};
            std::optional<ers::Diagnostic> error;

            ([&] {
                if (error)
                    return;

                auto cell = try_read_cell<std::tuple_element_t<I, Tuple>>(result, row, I);

                if (cell)
                    std::get<I>(out) = std::move(*cell);
                else
                    error.emplace(std::move(cell).extract_error());
            }(), ...);

            if (error)
                return std::move(*error);

            return out;
        }
    };
}


// Specializations -------------------------------------------------------------

template<typename... Ts>
struct flux::ext::row_reader<std::tuple<Ts...>> : impl::positional_reader<std::tuple<Ts...>> {};

template<typename A, typename B>
struct flux::ext::row_reader<std::pair<A, B>> : impl::positional_reader<std::pair<A, B>> {};
