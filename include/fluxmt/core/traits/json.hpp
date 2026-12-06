#pragma once

// std
#include <string>
#include <string_view>
#include <utility>

// ers
#include <erslib/contrib/json.hpp>
#include <erslib/core/type/maybe.hpp>

// fluxmt
#include <fluxmt/core/read/error_code.hpp>
#include <fluxmt/core/read/failure.hpp>
#include <fluxmt/core/value.hpp>
#include <fluxmt/core/value_traits.hpp>

// export
#include <fluxmt/export.hpp>


// Details ---------------------------------------------------------------------

namespace flux::impl {
    inline constexpr std::string_view json_type = "json";


    FLUXMT_EXPORT const std::string* json_text_of(const Value& value) noexcept;
}


// Specializations -------------------------------------------------------------

template<utl::JsonTraits Traits>
struct flux::ext::value_traits<utl::TNode<Traits>> : value_codec<utl::TNode<Traits>, value_traits<utl::TNode<Traits>>> {
    using node_type = utl::TNode<Traits>;


    template<typename OnError>
    static impl::failure_result_t<OnError> encode_with(const node_type& json, OnError&&) {
        return Value(custom_value_t {
            .type = std::string(impl::json_type),
            .text = json.to_string(utl::EFormat::Minimized),
        });
    }

    template<typename OnError>
    static impl::failure_result_t<OnError> decode_with(const Value& value, OnError&& on_error) {
        auto text = impl::json_text_of(value);
        
        if (!text)
            return on_error(impl::mismatch("json", value));


        auto parsed = utl::try_from_string<node_type>(*text);

        if (!parsed) {
            return on_error(impl::read_failure_t {
                .code   = EReadError::MalformedCell,
                .wanted = "json",
                .got    = value,
            });
        }


        return std::move(*parsed);
    }
};
