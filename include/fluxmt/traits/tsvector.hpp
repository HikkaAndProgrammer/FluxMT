#pragma once

// std
#include <string>
#include <string_view>
#include <utility>

// fluxmt
#include <fluxmt/core/value.hpp>
#include <fluxmt/core/value_traits.hpp>
#include <fluxmt/traits/string.hpp>


// Definition ------------------------------------------------------------------

namespace flux::impl {
    class tsvector {
    public:
        // Member functions

        tsvector() = default;

        static tsvector from_text(std::string text) {
            return tsvector(std::move(text));
        }


        // Observers

        std::string_view text() const noexcept {
            return _text;
        }

        bool empty() const noexcept {
            return _text.empty();
        }

        bool operator==(const tsvector&) const = default;


    private:
        explicit tsvector(std::string text) :
            _text(std::move(text)) {
        }

        std::string _text;
    };
}


// Specializations -------------------------------------------------------------

template<>
struct flux::ext::value_traits<flux::impl::tsvector> : value_codec<impl::tsvector, value_traits<impl::tsvector>> {
    template<typename OnError>
    static impl::failure_result_t<OnError> encode_with(const impl::tsvector& what, OnError&&) {
        return Value(std::string(what.text()));
    }

    template<typename OnError>
    static impl::failure_result_t<OnError> decode_with(const Value& value, OnError&& on_error) {
        if (auto text = value_traits<std::string>::maybe_decode(value))
            return impl::tsvector::from_text(std::move(*text));

        return on_error([&] {
            return value_traits<std::string>::try_decode(value).extract_error();
        });
    }
};


// Exports ---------------------------------------------------------------------

namespace flux {
    using impl::tsvector;
}
