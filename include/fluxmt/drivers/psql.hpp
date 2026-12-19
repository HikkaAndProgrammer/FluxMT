#pragma once

// Includes --------------------------------------------------------------------

#include <fluxmt/core.hpp>
#include <fluxmt/drivers/psql/backend.hpp>
#include <fluxmt/drivers/psql/column_type.hpp>
#include <fluxmt/drivers/psql/connection.hpp>
#include <fluxmt/drivers/psql/ddl.hpp>
#include <fluxmt/drivers/psql/dialect.hpp>
#include <fluxmt/drivers/psql/error.hpp>
#include <fluxmt/drivers/psql/executor.hpp>
#include <fluxmt/drivers/psql/expressions/json.hpp>
#include <fluxmt/drivers/psql/expressions/search.hpp>
#include <fluxmt/drivers/psql/options.hpp>
#include <fluxmt/drivers/psql/orm.hpp>
#include <fluxmt/drivers/psql/params.hpp>
#include <fluxmt/drivers/psql/result.hpp>
#include <fluxmt/drivers/psql/tsquery.hpp>
#include <fluxmt/drivers/psql/tx.hpp>
#include <fluxmt/executors.hpp>


// Exports ---------------------------------------------------------------------

namespace flux::psql {
    using impl::psql::backend;
    using impl::psql::options_t;

    using impl::psql::Database;
    using impl::psql::ReadTx;
    using impl::psql::Tx;
    using impl::psql::TxOf;


    using impl::psql::dialect;
    using impl::psql::postgres_dialect;
    using impl::psql::reserved_words;

    using impl::psql::tsquery_word;
    using impl::psql::tsquery_words;
}


namespace flux::psql::ddl {
    using impl::psql::create_table;
    using impl::psql::create_schema;
    using impl::psql::schema_ddl;
    using impl::psql::canonical_declaration;
    using impl::psql::extension_statements;

    using impl::psql::table_declaration_t;
    using impl::psql::table_declaration;
    using impl::psql::table_declarations;
}
