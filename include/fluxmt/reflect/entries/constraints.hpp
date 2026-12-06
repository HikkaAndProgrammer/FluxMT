#pragma once

// std
#include <array>
#include <string_view>

// ers
#include <erslib/core/type/fixed_string.hpp>
#include <erslib/core/type/general.hpp>

// fluxmt
#include <fluxmt/reflect/entries/type.hpp>


namespace flux::impl {
    enum class EActionOnDelete : ers::u8 {
        None,
        Cascade,
        SetNull,
        SetDefault,
        Restrict,
    };
}


namespace flux::impl {
    template<ers::fixed_string... Fields>
    struct Pk {
        using type = EType::Pk;
        static constexpr std::array<std::string_view, sizeof...(Fields)> columns { Fields.to_sv()... };
    };

    template<ers::fixed_string... Fields>
    struct Unique {
        using type = EType::Unique;
        static constexpr std::array<std::string_view, sizeof...(Fields)> columns { Fields.to_sv()... };
    };

    template<
        ers::fixed_string Field,
        ers::fixed_string RefTable,
        ers::fixed_string RefColumn,
        EActionOnDelete OnDelete = EActionOnDelete::None
    >
    struct Fk {
        using type = EType::Fk;

        static constexpr std::string_view column = Field.to_sv();
        static constexpr std::string_view table = RefTable.to_sv();
        static constexpr std::string_view ref_column = RefColumn.to_sv();
        static constexpr EActionOnDelete on_delete = OnDelete;

        static constexpr std::array<std::string_view, 1> columns { column };
        static constexpr std::array<std::string_view, 1> references { table };
    };

    template<ers::fixed_string Expr>
    struct Check {
        using type = EType::Check;
        static constexpr std::string_view expression = Expr.to_sv();
    };
}
