#pragma once

// ers
#include <erslib/core/type/error_code.hpp>


// Macros ----------------------------------------------------------------------

#define FLUXMT_READ_ERRORS(X) \
    X(NoRows, "Query returned no rows") \
    X(TooManyRows, "Query returned more rows than expected") \
    X(ColumnMissing, "Column is missing from the result") \
    X(NullValue, "NULL where a value is required") \
    X(TypeMismatch, "Value has a different type than requested") \
    X(OutOfRange, "Value does not fit the requested type") \
    X(ShapeMismatch, "Result shape does not match the requested type") \
    X(MalformedCell, "Driver sent a cell that cannot be parsed")


// Implementation --------------------------------------------------------------

ERS_MAKE_ERROR_CODES(flux::impl, EReadError, "read", FLUXMT_READ_ERRORS)

#undef FLUXMT_READ_ERRORS


// Exports ---------------------------------------------------------------------

namespace flux {
    using impl::EReadError;
}
