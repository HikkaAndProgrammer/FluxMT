#pragma once

// std
#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// ers
#include <erslib/core/fwd.hpp>
#include <erslib/core/localization.hpp>
#include <erslib/core/thread_safe/snapshot.hpp>
#include <erslib/core/type/maybe.hpp>
#include <erslib/core/type/result.hpp>

// fluxmt
#include <fluxmt/core/traits.hpp>
#include <fluxmt/core/value.hpp>
#include <fluxmt/query/dialect.hpp>
#include <fluxmt/query/error_code.hpp>
#include <fluxmt/query/statement.hpp>

// export
#include <fluxmt/export.hpp>


// Fwd -------------------------------------------------------------------------

namespace flux::impl {
    class BoundQuery;
    class QueryRef;
    class QueryStore;

    class QueryDomain;
    using QueryDomainPtr = std::shared_ptr<const QueryDomain>;

    struct query_catalog_t;
    using query_catalog_ptr = std::shared_ptr<const query_catalog_t>;

    struct prepared_t;
    using prepared_ptr = std::shared_ptr<const prepared_t>;
}


// Details ---------------------------------------------------------------------

namespace flux::impl {
    struct query_slot_t {
        size_t offset;
        size_t length;
        size_t index;
    };

    struct compiled_query_t {
        std::shared_ptr<const std::string> text;
        std::vector<query_slot_t> slots;
        size_t arity = 0;
    };
}


// Domain ----------------------------------------------------------------------

namespace flux::impl {
    class FLUXMT_EXPORT QueryDomain {
    public:
        static constexpr std::string_view domain = "queries";


        // Validators

        static ers::Status validate(const ers::DomainPtr& built);


        // Loaders

        static ers::Result<QueryDomainPtr> load(const ers::DomainView& view);


        // Accessors

        const compiled_query_t* find(std::string_view label) const noexcept;

        size_t size() const noexcept { return _queries.size(); }
        const ers::DomainPtr& source() const noexcept { return _source; }


    private:
        ers::DomainPtr _source;
        ers::StringMap<compiled_query_t> _queries;


        explicit QueryDomain(ers::DomainPtr source) :
            _source(std::move(source)) {
        }
    };


    struct query_catalog_t {
        ers::StringMap<QueryDomainPtr> dialects;
        std::string fallback;


        const QueryDomain* find(std::string_view dialect) const noexcept {
            auto it = dialects.find(dialect);

            if (it == dialects.end())
                it = dialects.find(std::string_view(fallback));

            return it == dialects.end() ? nullptr : it->second.get();
        }
    };


    struct prepared_t {
        query_catalog_ptr catalog;
        std::string dialect;
        std::shared_ptr<const std::string> text;
        size_t arity = 0;
    };
}


// Store -----------------------------------------------------------------------

namespace flux::impl {
    class FLUXMT_EXPORT QueryStore {
    public:
        // Member functions

        QueryStore() = default;

        QueryStore(const QueryStore&) = delete;
        QueryStore& operator=(const QueryStore&) = delete;


        // Loaders

        ers::Status attach(ers::LocaleTable& table);
        ers::Status publish(const ers::LocaleTable& table);


        // Accessors

        query_catalog_ptr current() const noexcept;


        // Generators

        QueryRef ref(std::string label) const;


    private:
        ers::thread_safe::Snapshot<query_catalog_t> _current;
    };


    class FLUXMT_EXPORT QueryRef {
    public:
        // Member functions

        QueryRef(const QueryStore& store, std::string label);


        // Observers

        std::string_view label() const noexcept;


        // Executors

        ers::Result<prepared_ptr> resolve(const Dialect& dialect) const;


        // Generators

        template<typename... Args>
        BoundQuery bind(Args&&... args) const;


    private:
        struct state_t {
            const QueryStore* store;
            std::string label;
            ers::thread_safe::Snapshot<prepared_t> cache;
        };

        std::shared_ptr<state_t> _state;
    };


    class FLUXMT_EXPORT BoundQuery {
    public:
        // Member functions

        BoundQuery(QueryRef ref, std::vector<Value> params) :
            _ref(std::move(ref)),
            _params(std::move(params)) {
        }


        // Observers

        std::string_view label() const noexcept { return _ref.label(); }


        // Executors

        ers::Result<statement_t> to_statement(const Dialect& dialect) const;


    private:
        QueryRef _ref;
        std::vector<Value> _params;
    };


    template<typename... Args>
    BoundQuery QueryRef::bind(Args&&... args) const {
        std::vector<Value> params;
        
        params.reserve(sizeof...(Args));
        (params.push_back(encode(std::forward<Args>(args))), ...);

        return BoundQuery(*this, std::move(params));
    }
}


// Exports ---------------------------------------------------------------------

namespace flux {
    using impl::BoundQuery;
    using impl::QueryDomain;
    using impl::QueryRef;
    using impl::QueryStore;
}
