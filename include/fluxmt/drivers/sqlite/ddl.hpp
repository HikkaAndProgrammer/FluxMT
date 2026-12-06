#pragma once

// std
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <meta>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

// ers
#include <erslib/core/meta.hpp>

// fluxmt
#include <fluxmt/drivers/shared/ddl.hpp>
#include <fluxmt/drivers/sqlite/column_type.hpp>
#include <fluxmt/reflect.hpp>


// Extension points ------------------------------------------------------------

namespace flux::ext {
    template<typename E>
    struct sqlite_ddl {};
}


// Details ---------------------------------------------------------------------

namespace flux::impl::sqlite {
    using shared::constraint_context;
    using shared::index_context;

    using shared::field_list;
    using shared::join;
    using shared::on_delete_text;
    using shared::sql_literal;


    template<typename E>
    concept IsConstraintDdl = requires(const constraint_context& ctx) {
        { ext::sqlite_ddl<E>::constraint(ctx) } -> std::convertible_to<std::string>;
    };

    template<typename E>
    concept IsColumnDdl = requires {
        { E::field } -> std::convertible_to<std::string_view>;
        { ext::sqlite_ddl<E>::column() } -> std::convertible_to<std::string>;
    };

    template<typename E>
    concept IsIndexDdl = requires(const index_context& ctx) {
        { ext::sqlite_ddl<E>::index(ctx) } -> std::convertible_to<std::string>;
    };
}


// Specializations -------------------------------------------------------------

template<typename E>
    requires flux::impl::IsEntryOf<E, flux::impl::EType::Pk>
struct flux::ext::sqlite_ddl<E> {
    static consteval std::string constraint(const impl::sqlite::constraint_context& ctx) {
        return "CONSTRAINT " + std::string(ctx.name) + " PRIMARY KEY " + impl::sqlite::field_list(E::columns);
    }
};

template<typename E>
    requires flux::impl::IsEntryOf<E, flux::impl::EType::Unique>
struct flux::ext::sqlite_ddl<E> {
    static consteval std::string constraint(const impl::sqlite::constraint_context& ctx) {
        return "CONSTRAINT " + std::string(ctx.name) + " UNIQUE " + impl::sqlite::field_list(E::columns);
    }
};

template<typename E>
    requires flux::impl::IsEntryOf<E, flux::impl::EType::Fk>
struct flux::ext::sqlite_ddl<E> {
    static consteval std::string constraint(const impl::sqlite::constraint_context& ctx) {
        return "CONSTRAINT " + std::string(ctx.name)
            + " FOREIGN KEY (" + std::string(E::column)
            + ") REFERENCES " + std::string(E::table)
            + " (" + std::string(E::ref_column) + ')'
            + std::string(impl::sqlite::on_delete_text(E::on_delete));
    }
};

template<typename E>
    requires flux::impl::IsEntryOf<E, flux::impl::EType::Check>
struct flux::ext::sqlite_ddl<E> {
    static consteval std::string constraint(const impl::sqlite::constraint_context& ctx) {
        return "CONSTRAINT " + std::string(ctx.name) + " CHECK (" + std::string(E::expression) + ')';
    }
};

template<typename E>
    requires flux::impl::IsEntryOf<E, flux::impl::EType::Default>
struct flux::ext::sqlite_ddl<E> {
    static consteval std::string column() {
        return " DEFAULT " + impl::sqlite::sql_literal(E::value);
    }
};

template<typename E>
    requires flux::impl::IsEntryOf<E, flux::impl::EType::Index>
struct flux::ext::sqlite_ddl<E> {
    static_assert(E::method == flux::impl::EIndexMethod::BTree, "SQLite supports btree indexes only.");

    static consteval std::string index(const impl::sqlite::index_context& ctx) {
        std::string out = "CREATE INDEX IF NOT EXISTS " + std::string(ctx.name)
            + " ON " + std::string(ctx.table)
            + " (" + std::string(E::expression) + ')';

        if constexpr (!E::where.empty())
            out += " WHERE " + std::string(E::where);

        return out;
    }
};


// Tables ----------------------------------------------------------------------

namespace flux::impl::sqlite {
    template<IsEntity T, std::meta::info M>
    consteval std::string column_definition() {
        std::string out = std::string(column_name<M>) + ' ' + std::string(column_sql_type<M>);

        if constexpr (is_identity_column<T, M>) {
            static_assert(primary_key<T>.size() == 1 && primary_key<T>[0] == column_name<M>,
                "SQLite AUTOINCREMENT needs the identity column to be the whole primary key.");

            static_assert(column_sql_type<M> == "INTEGER",
                "SQLite AUTOINCREMENT needs an INTEGER column.");

            out += " CONSTRAINT " + std::string(pk_constraint<T>) + " PRIMARY KEY AUTOINCREMENT";
        } else if constexpr (!column_is_nullable<M>) {
            out += " NOT NULL";
        }

        template for (constexpr auto it : declaration_list<T>) {
            using entry = entry_type<it>;

            if constexpr (IsColumnDdl<entry>) {
                if constexpr (entry::field == column_name<M>)
                    out += ext::sqlite_ddl<entry>::column();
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
                if constexpr (!(IsEntryOf<entry, EType::Pk> && has_identity<T>)) {
                    out.push_back(ext::sqlite_ddl<entry>::constraint({
                        .name   = ers::meta::name_v<it>,
                        .schema = {}
                    }));
                }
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
            "CREATE TABLE IF NOT EXISTS " + std::string(table_name<T>) + " (\n" + join(lines, ",\n") + "\n)"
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

namespace flux::impl::sqlite {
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
                out[i++] = std::define_static_string(ext::sqlite_ddl<entry>::index({
                    .name  = ers::meta::name_v<it>,
                    .table = table_name<T>
                }));
            }
        }

        return out;
    }

    template<IsEntity T>
    constexpr auto index_statements = build_index_statements<T>();
}
