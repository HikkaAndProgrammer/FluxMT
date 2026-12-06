#pragma once

// std
#include <array>
#include <string_view>

// ers
#include <erslib/core/type/fixed_string.hpp>

// fluxmt
#include <fluxmt/reflect/entries/type.hpp>


namespace flux::impl {
    template<ers::fixed_string Field, auto Value>
    struct Default {
        using type = EType::Default;

        static constexpr std::string_view field = Field.to_sv();
        static constexpr auto value = Value;

        static constexpr std::array<std::string_view, 1> columns { field };
    };

    template<ers::fixed_string Field>
    struct Identity {
        using type = EType::Identity;

        static constexpr std::string_view field = Field.to_sv();

        static constexpr std::array<std::string_view, 1> columns { field };
    };
}
