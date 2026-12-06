#pragma once

// std
#include <string_view>

// ers
#include <erslib/core/enum.hpp>
#include <erslib/core/type/fixed_string.hpp>
#include <erslib/core/type/general.hpp>

// fluxmt
#include <fluxmt/reflect/entries/type.hpp>


namespace flux::impl {
    enum class EIndexMethod : ers::u8 {
        BTree,
        Hash,
        Gin,
        Gist,
        Brin,
    };
}

template<>
struct ers::enum_traits<flux::impl::EIndexMethod> {
    using from = lower_case_t;
    using to = lower_case_t;
};


namespace flux::impl {
    template<EIndexMethod Method, ers::fixed_string Expression, ers::fixed_string Where = "">
    struct Index {
        using type = EType::Index;

        static constexpr EIndexMethod method = Method;
        static constexpr std::string_view expression = Expression.to_sv();
        static constexpr std::string_view where = Where.to_sv();
    };
}
