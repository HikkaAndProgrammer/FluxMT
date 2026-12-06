#pragma once

// Includes --------------------------------------------------------------------

#include <fluxmt/reflect/declaration.hpp>
#include <fluxmt/reflect/entries.hpp>
#include <fluxmt/reflect/members.hpp>
#include <fluxmt/reflect/schema.hpp>


// Exports ---------------------------------------------------------------------

namespace flux::reflect {
    using impl::Declaration;

    using impl::Schema;
    using impl::NoSchema;
    using impl::Table;
    using impl::Extension;

    using impl::Pk;
    using impl::Unique;
    using impl::Fk;
    using impl::Check;
    using impl::EActionOnDelete;

    using impl::Default;
    using impl::Identity;

    using impl::Index;
    using impl::EIndexMethod;

    using impl::raw_sql;

    using impl::Column;
    using impl::Skip;
}


namespace flux::reflect {
    using impl::IsEntity;
    using impl::IsSchemaType;

    using impl::table_name;
    using impl::schema_of;
    using impl::schema_name;
    using impl::qualified_name;

    using impl::entities_of;
    using impl::extensions_of;

    using impl::primary_key;
    using impl::pk_constraint;
    using impl::pk_members;
    using impl::is_pk_column;
    using impl::is_identity_column;
    using impl::identity_column;
    using impl::has_identity;

    using impl::is_declaration_valid;

    using impl::column_name;
    using impl::column_count;
    using impl::has_column;
    using impl::is_skipped;
}
