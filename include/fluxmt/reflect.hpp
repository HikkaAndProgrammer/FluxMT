#pragma once

// Includes --------------------------------------------------------------------

#include <fluxmt/reflect/declaration.hpp>
#include <fluxmt/reflect/entries.hpp>
#include <fluxmt/reflect/members.hpp>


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
