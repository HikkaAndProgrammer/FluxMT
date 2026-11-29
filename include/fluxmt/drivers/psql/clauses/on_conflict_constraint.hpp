#pragma once

// std
#include <string>
#include <utility>

// fluxmt
#include <fluxmt/query/slot.hpp>
#include <fluxmt/sql/clauses/identity.hpp>
#include <fluxmt/sql/clauses/tag.hpp>


// Slot ------------------------------------------------------------------------

namespace flux::impl::slots {
    inline constexpr slot_t conflict_constraint {
        .name  = "flux.conflict_constraint",
        .arity = EArity::Single,
    };
}


// Layout and clause -----------------------------------------------------------

namespace flux::impl::psql {
    inline constexpr slot_info_t conflict_constraint_fragment {
        .slot   = &slots::conflict_constraint,
        .prefix = "\nON CONFLICT ON CONSTRAINT ",
    };


    inline SqlClause<&slots::conflict_constraint, no_needs> on_conflict_constraint(std::string name) {
        return SqlClause<&slots::conflict_constraint, no_needs>(
            clauses::identifier(&slots::conflict_constraint, std::move(name)));
    }
}
