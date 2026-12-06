# Targets

## Overview

| Feature                                    | psql    | sqlite       | valkey              |
| ------------------------------------------ | ------- | ------------ | ------------------- |
| Client library                             | libpqxx | SQLite C API | libvalkey           |
| Connection pool (`Pool<Backend>`)          | yes     | yes          | yes                 |
| Typed builders (`<driver>::orm`)           | yes     | yes          | no (`command(...)`) |
| Compile-time refusal of clauses and syntax | yes     | yes          | n/a                 |


## Backend feature flags

| Flag           | psql | sqlite | valkey |
| -------------- | ---- | ------ | ------ |
| `Sql`          | Y    | Y      | N      |
| `Transactions` | Y    | Y      | Y      |
| `Returning`    | Y    | Y      | N      |
| `Upsert`       | Y    | Y      | N      |
| `DistinctOn`   | Y    | N      | N      |
| `NativeArrays` | Y    | N      | N      |


## Connection

| Feature                               | psql                                   | sqlite                                           | valkey                                                                                         |
| ------------------------------------- | -------------------------------------- | ------------------------------------------------ | ---------------------------------------------------------------------------------------------- |
| Options                               | host, port, dbname, username, password | path, read_only, foreign_keys, wal, busy_timeout | host, port, unix_socket, username, password, client_name, db, connect_timeout, command_timeout |
| Default                               | localhost:5432                         | `:memory:`                                       | 127.0.0.1:6379, db 0                                                                           |
| In-memory database                    | no                                     | yes*                                             | no                                                                                             |
| Liveness check of a pooled connection | yes                                    | yes                                              | yes** (no round trip)                                                                          |

\* Every connection of a pool has its own, a shared test needs a file

\** Looks at the error state of the client context


## Transactions

| Feature                                                   | psql                                 | sqlite                             | valkey                                                           |
| --------------------------------------------------------- | ------------------------------------ | ---------------------------------- | ---------------------------------------------------------------- |
| Kinds of native transaction                               | `transaction`, `read_transaction`    | `transaction`, `write_transaction` | `session`, `transaction`                                         |
| Read-only transaction                                     | yes (`read_transaction`)             | no*                                | no                                                               |
| Take the write lock at the start                          | n/a                                  | yes (`write_transaction`)          | n/a                                                              |
| Optimistic locking (`watch`)                              | no                                   | no                                 | yes                                                              |
| Commands queued until commit (`queue(tx, ...)`)           | no                                   | no                                 | yes (`transaction`, runs `MULTI` / `EXEC`)                       |
| Commit and rollback by `with_tx` and `try_with_tx`        | yes                                  | yes                                | yes: `session` unwatches, `transaction` runs `EXEC` or `DISCARD` |
| Retry of a whole transaction (`tx_options_t::retries`)    | yes: serialization failure, deadlock | yes: busy, locked snapshot         | yes: `EXEC` refused after a watched key changed, busy            |
| Callable takes a native transaction, `Tx<...>` or nothing | yes                                  | yes                                | yes                                                              |

\* Open read-only through `read_only`


## SQL text

| Feature                                          | psql                                                        | sqlite                         | valkey                           |
| ------------------------------------------------ | ----------------------------------------------------------- | ------------------------------ | -------------------------------- |
| Placeholder                                      | `$1`                                                        | `?1`                           | `$1`, a word of the command line |
| `SELECT`, `INSERT`, `UPDATE`, `DELETE`, `EXISTS` | yes                                                         | yes                            | n/a                              |
| `WITH` (CTE) and `UNION`                         | yes                                                         | yes                            | n/a                              |
| `RETURNING`                                      | yes                                                         | yes                            | n/a                              |
| Upsert                                           | `ON CONFLICT ... DO UPDATE`                                 | `ON CONFLICT ... DO UPDATE`    | n/a                              |
| `ON CONFLICT ON CONSTRAINT name`                 | yes                                                         | no*                            | n/a                              |
| Reference to the new row in upsert               | `excluded.col`                                              | `excluded.col`                 | n/a                              |
| `DISTINCT ON`                                    | yes: `distinct_on(...)`, refused together with `distinct()` | no                             | n/a                              |
| `ILIKE`                                          | native operator                                             | `lower(a) LIKE lower(b)`       | n/a                              |
| Cast                                             | `x::type`                                                   | `CAST(x AS type)`              | n/a                              |
| `col = ANY(array)`                               | native                                                      | spread into `IN (?1, ?2, ...)` | n/a                              |
| `OFFSET` without `LIMIT`                         | plain `OFFSET`                                              | `LIMIT -1 OFFSET ?`            | n/a                              |
| `now()`                                          | `now()`                                                     | `CURRENT_TIMESTAMP`            | n/a                              |
| `greatest(a, b, ...)` and `least(...)`           | native                                                      | `max(a, b)` and `min(a, b)`    | n/a                              |
| Other function names                             | kept as written                                             | kept as written                | n/a                              |
| Native array type                                | yes                                                         | no                             | n/a                              |
| JSON field access `->`, `->>`                    | `doc -> $1::text`                                           | `doc -> CAST(?1 AS text)` (SQLite 3.38+) | n/a                    |
| `json_object`, `json_array`                      | `jsonb_build_object`, `jsonb_build_array`                   | `json_object`, `json_array`    | n/a                              |
| JSON containment, key and path tests             | `@>`, `jsonb_exists*`, `jsonb_extract_path*`                | not supported                  | n/a                              |
| Full text search                                 | `to_tsvector`, `@@`, `ts_rank`, `*_tsquery`                 | not supported (FTS5 is another model) | n/a                       |

\* Refused at compile time, or `ForeignSlot` through an erased query


## Parameters and values

A command of a Valkey target is a line of words, `SET $1 $2`, and each `$N` is one argument of the command.

| `flux::Value` alternative          | psql                                 | sqlite                             | valkey                  |
| ---------------------------------- | ------------------------------------ | ---------------------------------- | ----------------------- |
| NULL                               | yes                                  | yes                                | `std::invalid_argument` |
| bool                               | yes                                  | only as 0 or 1                     | `1` or `0`              |
| i64                                | yes                                  | yes                                | its text                |
| u64                                | yes                                  | yes, max is i64                    | its text                |
| f64                                | yes                                  | yes                                | its text                |
| string                             | yes, borrowed for the call (`zview`) | yes                                | yes                     |
| bytes                              | yes (`bytea`)                        | yes (blob)                         | yes                     |
| timestamp, date, uuid              | as ISO text, the server casts        | stored as text                     | as ISO text             |
| array (`value_array_t`)            | as one `{...}` text parameter        | `std::invalid_argument`, use `ANY` | `std::invalid_argument` |
| map (`value_map_t`)                | `std::invalid_argument`, send jsonb  | `std::invalid_argument`            | `std::invalid_argument` |
| custom (`custom_value_t`)          | its text                             | text                               | its text                |
| JSON (`utl::Json`)                 | as text, the server casts it         | text                               | its text                |
| Parameter types sent to the server | untyped text                         | typed binding                      | bulk strings            |


## Execution

| Feature                        | psql                           | sqlite                              | valkey                                                                           |
| ------------------------------ | ------------------------------ | ----------------------------------- | -------------------------------------------------------------------------------- |
| `executor_traits` for          | every `pqxx::transaction_base` | every `sqlite::transaction_base`    | every `valkey::transaction_base`                                                 |
| Result of a statement          | `pqxx::result`                 | `sqlite::result_t`                  | `Value`: integer, string, array or NULL                                          |
| Affected rows                  | `result.affected_rows()`       | `affected`                          | n/a                                                                              |
| Last inserted id               | through `RETURNING`            | `last_insert_rowid`, or `RETURNING` | n/a                                                                              |
| `with_query`, `try_with_query` | yes                            | yes                                 | yes, with `command(...)` as the source                                           |
| Reading rows                   | `read<T>()` over `QueryResult` | `read<T>()` over `QueryResult`      | `read<T>()` over `QueryResult`; text replies parse into numbers, bools and bytes |
| Statement log (`set_log_hook`) | yes                            | yes                                 | yes, but not the commands queued by `queue(tx, ...)` |
| Stored queries (`QueryStore`)  | yes, `$N`                      | yes, `?N`                           | yes, `$N`                                            |

Note: SQLite columns declared `NUMERIC` or `DECIMAL` have NUMERIC affinity, so `'12.50'` is stored as `REAL 12.5` and `decimal_t` refuses it (`TypeMismatch`). Declare exact decimals as `TEXT`.

## Stored queries and the log

Stored queries are `.sql` files read by an erslib `LocaleTable` (domain `queries`). A text in `<root>/_common/queries/` is shared, one in `<root>/<dialect>/queries/` (`postgres`, `sqlite`, `valkey`) replaces it for that dialect, and a dialect without its own folder reads the fallback locale. The label of `queries/user/find.sql` is `user.find`. The text is written once with `$N`, the dialect renders its own placeholders. A file that does not parse (unterminated quote, a hole in the numbering, an empty text) rejects the whole domain on reload and the previous texts stay.

The statement log is one hook for every target: `set_log_hook(fn)` gets the backend, the label, the text, the number of parameters, the duration and the error of each statement run through `with_query`. Parameter values are never logged. `log_to(logger)` and `log_to_file(path)` write it through erslib logging. Transaction control (`BEGIN`, `COMMIT`) and valkey commands queued by `queue(tx, ...)` are not logged.


## Errors

| Error code (`EDbError`)            | psql                            | sqlite                                 | valkey                                             |
| ---------------------------------- | ------------------------------- | -------------------------------------- | -------------------------------------------------- |
| UniqueViolation                    | SQLSTATE `23505`                | unique, primary key, rowid             | n/a                                                |
| ForeignKeyViolation                | `23503`                         | foreign key                            | n/a                                                |
| CheckViolation                     | `23514`                         | check                                  | n/a                                                |
| NotNullViolation                   | `23502`                         | not null                               | n/a                                                |
| SerializationFailure               | `40001`                         | busy snapshot                          | `EXEC` refused after a watched key changed         |
| Deadlock                           | `40P01`                         | n/a                                    | n/a                                                |
| Busy                               | n/a                             | busy, locked                           | `BUSY`, `LOADING`, `TRYAGAIN`                      |
| Timeout                            | `57014`                         | interrupt                              | client timeout                                     |
| ConnectionLost                     | class `08`                      | cannot open, I/O error, not a database | I/O, end of file, protocol, other transport errors |
| PoolTimeout                        | yes, from the pool              | yes, from the pool                     | yes, from the pool                                 |
| Other                              | everything else                 | everything else                        | everything else, including error replies           |
| Retried by `tx_options_t::retries` | serialization failure, deadlock | busy, locked snapshot                  | serialization failure, busy                        |
