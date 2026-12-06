#pragma once

// std
#include <string>

// fluxmt
#include <fluxmt/drivers/psql/backend.hpp>
#include <fluxmt/drivers/psql/layouts.hpp>
#include <fluxmt/drivers/psql/expressions/aggregate.hpp>
#include <fluxmt/drivers/psql/expressions/json.hpp>
#include <fluxmt/drivers/psql/expressions/search.hpp>
#include <fluxmt/sql.hpp>

// export
#include <fluxmt/export.hpp>


namespace flux::impl::psql {
    using select_builder = QueryBuilder<backend, select_layout>;
    using insert_builder = QueryBuilder<backend, insert_layout>;
    using update_builder = QueryBuilder<backend, update_layout>;
    using delete_builder = QueryBuilder<backend, delete_layout>;
    using exists_builder = QueryBuilder<backend, exists_layout>;
}


namespace flux::psql::orm {
    using namespace flux::orm;
    using impl::psql::distinct_on;
    using impl::psql::on_conflict_constraint;
    using impl::psql::array_agg_of;
    using impl::psql::bool_and_of;
    using impl::psql::bool_or_of;
    using impl::psql::corr_of;
    using impl::psql::json_at_path;
    using impl::psql::json_has;
    using impl::psql::json_has_all;
    using impl::psql::json_has_any;
    using impl::psql::json_rows;
    using impl::psql::json_text_at_path;
    using impl::psql::mode_of;
    using impl::psql::percentile_cont;
    using impl::psql::percentile_disc;
    using impl::psql::phraseto_tsquery;
    using impl::psql::plainto_tsquery;
    using impl::psql::stddev_of;
    using impl::psql::string_agg;
    using impl::psql::to_tsvector;
    using impl::psql::ts_match;
    using impl::psql::ts_rank;
    using impl::psql::variance_of;
    using impl::psql::websearch_to_tsquery;

    FLUXMT_EXPORT impl::psql::select_builder select_from(std::string table, std::string alias = "");
    FLUXMT_EXPORT impl::psql::select_builder select();
    FLUXMT_EXPORT impl::psql::insert_builder insert_into(std::string table);
    FLUXMT_EXPORT impl::psql::update_builder update(std::string table);
    FLUXMT_EXPORT impl::psql::delete_builder delete_from(std::string table);
    FLUXMT_EXPORT impl::psql::exists_builder exists_in(std::string table);
}
