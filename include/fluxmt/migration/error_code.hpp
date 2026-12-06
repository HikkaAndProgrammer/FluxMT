#pragma once

// ers
#include <erslib/core/type/error_code.hpp>


// Macros ----------------------------------------------------------------------

#define FLUXMT_MIGRATION_ERRORS(X) \
    X(ReservedSchema, "Schema is reserved for flux") \
    X(UnrecordedSchema, "Schema has tables but flux has no records of it") \
    X(ClaimsUndeclared, "Migration claims something not declared in code") \
    X(DropsDeclared, "Migration drops something still declared in code") \
    X(UnknownDirective, "Unknown directive") \
    X(MisplacedDirective, "Directive is not allowed here") \
    X(BadName, "Migration name doesn't exist") \
    X(ForbiddenStatement, "Statement is not allowed in a migration") \
    X(DuplicateVersion, "Version is used by more than one migration") \
    X(StepFailed, "Migration step failed") \
    X(SchemaCreateFailed, "Creating the schema failed") \
    X(Mismatch, "Database does not match the code")


// Implementation --------------------------------------------------------------

ERS_MAKE_ERROR_CODES(flux::impl, EMigrationError, "migration", FLUXMT_MIGRATION_ERRORS)

#undef FLUXMT_MIGRATION_ERRORS


// Exports ---------------------------------------------------------------------

namespace flux {
    using impl::EMigrationError;
}
