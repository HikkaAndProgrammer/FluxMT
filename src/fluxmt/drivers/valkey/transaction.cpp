#include "fluxmt/drivers/valkey/transaction.hpp"

// std
#include <stdexcept>
#include <string>

// fluxmt
#include <fluxmt/drivers/valkey/error.hpp>


// Implementation --------------------------------------------------------------

// transaction_base

flux::impl::valkey::transaction_base::transaction_base(connection& conn) noexcept :
    _conn(conn) {
}

void flux::impl::valkey::transaction_base::watch(std::string_view key) {
    if (_queued)
        throw std::logic_error("watch() must come before the first queued command");

    _conn.exec({ "WATCH", std::string(key) });
    _watching = true;
}

flux::Value flux::impl::valkey::transaction_base::exec(std::span<const Value> args) {
    if (_queued)
        throw std::logic_error("exec() is not available after the first queued command, its answer comes with commit()");

    return _conn.exec(args);
}

flux::Value flux::impl::valkey::transaction_base::exec(std::initializer_list<Value> args) {
    return exec(std::span<const Value>(args.begin(), args.end()));
}

void flux::impl::valkey::transaction_base::unwatch() {
    if (!_watching)
        return;

    _watching = false;
    _conn.exec({ "UNWATCH" });
}


// session

flux::impl::valkey::session::session(connection& conn, std::string_view) :
    transaction_base(conn) {
}

flux::impl::valkey::session::~session() try {
    unwatch();
} catch (...) {
}

void flux::impl::valkey::session::commit() {
    unwatch();
}

void flux::impl::valkey::session::abort() {
    unwatch();
}


// transaction

flux::impl::valkey::transaction::transaction(connection& conn, std::string_view) :
    transaction_base(conn) {
}

flux::impl::valkey::transaction::~transaction() try {
    abort();
} catch (...) {
}

void flux::impl::valkey::transaction::queue(std::span<const Value> args) {
    if (_done)
        throw std::logic_error("the transaction is finished");

    if (!_queued) {
        _conn.exec({ "MULTI" });
        _queued = true;
    }

    auto reply = _conn.exec(args);
    const auto* status = reply.get_if<std::string>();

    if (!status || *status != "QUEUED")
        throw error(EDbError::Other, "unexpected reply to a queued command");
}

void flux::impl::valkey::transaction::queue(std::initializer_list<Value> args) {
    queue(std::span(args.begin(), args.end()));
}

const std::vector<flux::Value>& flux::impl::valkey::transaction::results() const noexcept {
    return _results;
}

void flux::impl::valkey::transaction::commit() {
    if (_done)
        return;

    _done = true;

    if (!_queued) {
        unwatch();
        return;
    }

    auto reply = _conn.exec({ "EXEC" });
    _watching = false;

    const auto* items = reply.get_if<value_array_t>();
    if (!items)
        throw error(EDbError::SerializationFailure, "a watched key changed, EXEC did nothing");

    _results = *items;
}

void flux::impl::valkey::transaction::abort() {
    if (_done)
        return;

    _done = true;

    if (_queued) {
        _watching = false;
        _conn.exec({ "DISCARD" });
    } else {
        unwatch();
    }
}
