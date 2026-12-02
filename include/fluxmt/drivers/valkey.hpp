#pragma once

// Includes --------------------------------------------------------------------

#include <fluxmt/core.hpp>
#include <fluxmt/drivers/valkey/args.hpp>
#include <fluxmt/drivers/valkey/backend.hpp>
#include <fluxmt/drivers/valkey/connection.hpp>
#include <fluxmt/drivers/valkey/dialect.hpp>
#include <fluxmt/drivers/valkey/error.hpp>
#include <fluxmt/drivers/valkey/executor.hpp>
#include <fluxmt/drivers/valkey/options.hpp>
#include <fluxmt/drivers/valkey/read.hpp>
#include <fluxmt/drivers/valkey/transaction.hpp>
#include <fluxmt/drivers/valkey/tx.hpp>
#include <fluxmt/executors.hpp>
#include <fluxmt/query.hpp>


// Exports ---------------------------------------------------------------------

namespace flux::valkey {
    using impl::valkey::backend;
    using impl::valkey::connection;
    using impl::valkey::error;
    using impl::valkey::options_t;

    using impl::valkey::transaction_base;
    using impl::valkey::session;
    using impl::valkey::transaction;

    using impl::valkey::Database;
    using impl::valkey::Session;
    using impl::valkey::Tx;
    using impl::valkey::TxOf;

    using impl::valkey::command;
    using impl::valkey::queue;

    using impl::valkey::read_scalar;
    using impl::valkey::try_read_scalar;
    using impl::valkey::maybe_read_scalar;

    using impl::valkey::read_list;
    using impl::valkey::try_read_list;
    using impl::valkey::maybe_read_list;

    using impl::valkey::read_tuple;
    using impl::valkey::try_read_tuple;
    using impl::valkey::maybe_read_tuple;

    using impl::valkey::read_hash;
    using impl::valkey::try_read_hash;
    using impl::valkey::maybe_read_hash;

    using impl::valkey::command_dialect;
    using impl::valkey::dialect;
}
