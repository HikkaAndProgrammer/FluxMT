#pragma once

// std
#include <algorithm>
#include <array>
#include <charconv>
#include <concepts>
#include <cstddef>
#include <meta>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

// ers
#include <erslib/core/enum.hpp>
#include <erslib/core/hashing/fnv.hpp>
#include <erslib/core/meta.hpp>
#include <erslib/core/type/fixed_string.hpp>
#include <erslib/core/type/general.hpp>

// fluxmt
#include <fluxmt/drivers/psql/column_type.hpp>
#include <fluxmt/reflect.hpp>


// Extension points ------------------------------------------------------------

namespace flux::ext {
    template<typename E>
    struct psql_ddl {};
}


// Details ---------------------------------------------------------------------

namespace flux::impl::psql {
    struct constraint_context {
        std::string_view name;
        std::string_view schema;
    };

    struct index_context {
        std::string_view name;
        std::string_view table;
    };


    template<typename E>
    concept IsConstraintDdl = requires(const constraint_context& ctx) {
        { ext::psql_ddl<E>::constraint(ctx) } -> std::convertible_to<std::string>;
    };

    template<typename E>
    concept IsColumnDdl = requires {
        { E::field } -> std::convertible_to<std::string_view>;
        { ext::psql_ddl<E>::column() } -> std::convertible_to<std::string>;
    };

    template<typename E>
    concept IsIndexDdl = requires(const index_context& ctx) {
        { ext::psql_ddl<E>::index(ctx) } -> std::convertible_to<std::string>;
    };


    template<std::ranges::input_range R>
    consteval std::string join(const R& what, std::string_view separator) {
        std::string out;
        bool first = true;

        for (const auto& it : what) {
            if (!first)
                out += separator;

            out += it;
            first = false;
        }

        return out;
    }

    consteval std::string field_list(std::span<const std::string_view> what) {
        return '(' + join(what, ", ") + ')';
    }

    consteval std::string_view on_delete_text(EActionOnDelete what) {
        switch (what) {
            case EActionOnDelete::Cascade:
                return " ON DELETE CASCADE";

            case EActionOnDelete::SetNull:
                return " ON DELETE SET NULL";

            case EActionOnDelete::SetDefault:
                return " ON DELETE SET DEFAULT";

            case EActionOnDelete::Restrict:
                return " ON DELETE RESTRICT";

            default:
                return "";
        }
    }

    template<typename T>
    consteval std::string sql_literal(const T& value) {
        if constexpr (IsRawSql<T>) {
            return std::string(T::sql);
        } else if constexpr (std::is_same_v<T, bool>) {
            return value ? "TRUE" : "FALSE";
        } else if constexpr (std::is_integral_v<T>) {
            char buffer[32] {};
            const auto [ptr, ec] = std::to_chars(buffer, buffer + sizeof(buffer), value);

            return std::string(buffer, ptr);
        } else {
            static_assert(
                requires { value.to_sv(); },
                "Default<> supports bool, integral, fixed_string and raw_sql values only."
            );

            std::string out = "'";

            for (const char it : value.to_sv()) {
                if (it == '\'')
                    out += '\'';

                out += it;
            }

            out += '\'';
            return out;
        }
    }
}


// Specializations -------------------------------------------------------------

template<typename E>
    requires flux::impl::IsEntryOf<E, flux::impl::EType::Pk>
struct flux::ext::psql_ddl<E> {
    static consteval std::string constraint(const impl::psql::constraint_context& ctx) {
        return "CONSTRAINT " + std::string(ctx.name) + " PRIMARY KEY " + impl::psql::field_list(E::columns);
    }
};

template<typename E>
    requires flux::impl::IsEntryOf<E, flux::impl::EType::Unique>
struct flux::ext::psql_ddl<E> {
    static consteval std::string constraint(const impl::psql::constraint_context& ctx) {
        return "CONSTRAINT " + std::string(ctx.name) + " UNIQUE " + impl::psql::field_list(E::columns);
    }
};

template<typename E>
    requires flux::impl::IsEntryOf<E, flux::impl::EType::Fk>
struct flux::ext::psql_ddl<E> {
    static consteval std::string constraint(const impl::psql::constraint_context& ctx) {
        return "CONSTRAINT " + std::string(ctx.name)
            + " FOREIGN KEY (" + std::string(E::column)
            + ") REFERENCES " + impl::qualify(ctx.schema, E::table)
            + " (" + std::string(E::ref_column) + ')'
            + std::string(impl::psql::on_delete_text(E::on_delete));
    }
};

template<typename E>
    requires flux::impl::IsEntryOf<E, flux::impl::EType::Check>
struct flux::ext::psql_ddl<E> {
    static consteval std::string constraint(const impl::psql::constraint_context& ctx) {
        return "CONSTRAINT " + std::string(ctx.name) + " CHECK (" + std::string(E::expression) + ')';
    }
};

template<typename E>
    requires flux::impl::IsEntryOf<E, flux::impl::EType::Default>
struct flux::ext::psql_ddl<E> {
    static consteval std::string column() {
        return " DEFAULT " + impl::psql::sql_literal(E::value);
    }
};

template<typename E>
    requires flux::impl::IsEntryOf<E, flux::impl::EType::Index>
struct flux::ext::psql_ddl<E> {
    static consteval std::string index(const impl::psql::index_context& ctx) {
        std::string out = "CREATE INDEX IF NOT EXISTS " + std::string(ctx.name)
            + " ON " + std::string(ctx.table)
            + " USING " + std::string(ers::enum_utils::to_string(E::method))
            + " (" + std::string(E::expression) + ')';

        if constexpr (!E::where.empty())
            out += " WHERE " + std::string(E::where);

        return out;
    }
};


// Tables ----------------------------------------------------------------------

namespace flux::impl::psql {
    template<IsEntity T, std::meta::info M>
    consteval std::string column_definition() {
        std::string out = std::string(column_name<M>) + ' ' + std::string(column_sql_type<M>);

        if constexpr (is_identity_column<T, M>)
            out += " GENERATED ALWAYS AS IDENTITY";
        else if constexpr (!column_is_nullable<M>)
            out += " NOT NULL";

        template for (constexpr auto it : declaration_list<T>) {
            using entry = entry_type<it>;

            if constexpr (IsColumnDdl<entry>) {
                if constexpr (entry::field == column_name<M>)
                    out += ext::psql_ddl<entry>::column();
            }
        }

        return out;
    }

    template<IsEntity T>
    consteval std::vector<std::string> table_definitions() {
        static_assert(is_declaration_valid<T>, "Declaration names a column that does not exist on the entity");

        std::vector<std::string> out;

        template for (constexpr auto m : column_list<T>)
            out.emplace_back(column_definition<T, m>());

        template for (constexpr auto it : declaration_list<T>) {
            using entry = entry_type<it>;

            if constexpr (IsConstraintDdl<entry>) {
                out.push_back(ext::psql_ddl<entry>::constraint({
                    .name   = ers::meta::name_v<it>,
                    .schema = schema_name<T>
                }));
            }
        }

        return out;
    }


    template<IsEntity T>
    consteval std::string_view create_table() {
        auto lines = table_definitions<T>();

        for (auto& it : lines)
            it.insert(0, "    ");

        return std::define_static_string(
            "CREATE TABLE IF NOT EXISTS " + std::string(qualified_name<T>) + " (\n" + join(lines, ",\n") + "\n)"
        );
    }

    template<IsEntity T>
    consteval std::string_view canonical_declaration() {
        auto lines = table_definitions<T>();
        std::ranges::sort(lines);

        return std::define_static_string(join(lines, "\n"));
    }
}


// Indexes ---------------------------------------------------------------------

namespace flux::impl::psql {
    template<IsEntity T>
    consteval size_t index_count() {
        size_t out = 0;

        template for (constexpr auto it : declaration_list<T>) {
            if constexpr (IsIndexDdl<entry_type<it>>)
                ++out;
        }

        return out;
    }

    template<IsEntity T>
    consteval auto build_index_statements() {
        std::array<std::string_view, index_count<T>()> out {};
        size_t i = 0;

        template for (constexpr auto it : declaration_list<T>) {
            using entry = entry_type<it>;

            if constexpr (IsIndexDdl<entry>) {
                out[i++] = std::define_static_string(ext::psql_ddl<entry>::index({
                    .name  = ers::meta::name_v<it>,
                    .table = qualified_name<T>
                }));
            }
        }

        return out;
    }

    template<IsEntity T>
    constexpr auto index_statements = build_index_statements<T>();
}


// Schemas ---------------------------------------------------------------------

namespace flux::impl::psql {
    template<IsSchemaType S>
    consteval std::string_view create_schema() {
        static_assert(!std::is_same_v<S, NoSchema>, "NoSchema is not a schema that can be created.");

        return std::define_static_string("CREATE SCHEMA IF NOT EXISTS " + std::string(S::name));
    }

    template<IsSchemaType S>
    consteval auto build_schema_ddl() {
        std::array<std::string_view, entities_of<S>.size() + 1> out {};
        size_t i = 0;

        out[i++] = create_schema<S>();

        template for (constexpr auto it : entities_of<S>)
            out[i++] = create_table<typename [:it:]>();

        return out;
    }

    template<IsSchemaType S>
    constexpr auto schema_ddl = build_schema_ddl<S>();


    template<IsSchemaType S>
    consteval auto build_extension_statements() {
        std::array<std::string_view, extensions_of<S>.size()> out {};
        size_t i = 0;

        for (const std::string_view name : extensions_of<S>)
            out[i++] = std::define_static_string("CREATE EXTENSION IF NOT EXISTS " + std::string(name));

        return out;
    }

    template<IsSchemaType S>
    constexpr auto extension_statements = build_extension_statements<S>();
}


// Declarations ----------------------------------------------------------------

namespace flux::impl::psql {
    struct table_declaration_t {
        std::string_view name;
        std::string_view ddl;
        std::string_view text;
        std::span<const std::string_view> indexes;
        ers::u64 hash = 0;
    };


    template<IsEntity T>
    consteval table_declaration_t table_declaration() {
        constexpr std::string_view text = canonical_declaration<T>();

        return {
            .name    = qualified_name<T>,
            .ddl     = create_table<T>(),
            .text    = text,
            .indexes = index_statements<T>,
            .hash    = ers::Fnv1AHash<std::string_view> {}(text),
        };
    }

    template<IsSchemaType S>
    consteval auto build_table_declarations() {
        std::array<table_declaration_t, entities_of<S>.size()> out {};
        size_t i = 0;

        template for (constexpr auto it : entities_of<S>)
            out[i++] = table_declaration<typename [:it:]>();

        return out;
    }

    template<IsSchemaType S>
    constexpr auto table_declarations = build_table_declarations<S>();
}
