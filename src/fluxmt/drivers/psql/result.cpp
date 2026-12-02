#include "fluxmt/drivers/psql/result.hpp"

// fluxmt
#include <fluxmt/drivers/psql/cell.hpp>


// Implementation --------------------------------------------------------------

ers::Result<flux::Value> flux::impl::psql::fetch_cell(const pqxx::result& result, size_t row, size_t column) {
    auto number = static_cast<pqxx::row_size_type>(column);
    auto field = result[static_cast<pqxx::result_size_type>(row)][number];

    if (field.is_null())
        return Value();

    return decode_cell(result.column_type(number), field.view())
        .context("column '{}'", result.column_name(number));
}
