#pragma once

// std
#include <array>
#include <concepts>
#include <string_view>


namespace flux::impl::EType {
    struct Schema {};
    struct Table {};
    struct Extension {};

    struct Pk {};
    struct Unique {};
    struct Fk {};
    struct Check {};

    struct Default {};
    struct Identity {};
    struct Index {};
}


namespace flux::impl {
    template<typename T, typename Type>
    concept IsEntryOf = requires { typename T::type; }
        && std::same_as<typename T::type, Type>;


    template<typename E>
    constexpr auto entry_columns = [] {
        if constexpr (requires { E::columns; })
            return E::columns;
        else
            return std::array<std::string_view, 0> {};
    }();

    template<typename E>
    constexpr auto entry_references = [] {
        if constexpr (requires { E::references; })
            return E::references;
        else
            return std::array<std::string_view, 0> {};
    }();
}
