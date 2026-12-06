#include "fluxmt/query/store.hpp"

// std
#include <algorithm>

// ers
#include <erslib/core/convert/number.hpp>
#include <erslib/core/stdlib/ctype.hpp>
#include <erslib/core/util/string.hpp>


// Details ---------------------------------------------------------------------

namespace {
    using flux::impl::EQueryError;

    constexpr size_t npos = std::string_view::npos;
    constexpr size_t max_params = 65535;

    constexpr std::string_view key_group = "sql";
    constexpr std::string_view key_prefix = "sql.";


    bool is_ident_char(char c) {
        return ers::is_alnum(c) || c == '_' || c == '$';
    }

    size_t skip_quoted(std::string_view text, size_t from, char quote) {
        for (size_t i = from + 1; i < text.size(); ++i) {
            if (text[i] != quote)
                continue;

            if (i + 1 < text.size() && text[i + 1] == quote) {
                ++i;
                continue;
            }

            return i + 1;
        }

        return npos;
    }

    size_t skip_line_comment(std::string_view text, size_t from) {
        size_t end = text.find('\n', from);
        return end == npos ? text.size() : end + 1;
    }

    size_t skip_block_comment(std::string_view text, size_t from) {
        size_t depth = 0;

        for (size_t i = from; i + 1 < text.size();) {
            const auto pair = text.substr(i, 2);

            if (pair == "/*") {
                ++depth;
                i += 2;
            } else if (pair == "*/") {
                i += 2;

                if (--depth == 0)
                    return i;
            } else {
                ++i;
            }
        }

        return npos;
    }

    size_t tag_length(std::string_view text, size_t from) {
        size_t i = from + 1;

        if (i < text.size() && (ers::is_alpha(text[i]) || text[i] == '_')) {
            while (i < text.size() && (ers::is_alnum(text[i]) || text[i] == '_'))
                ++i;
        }

        return i < text.size() && text[i] == '$' ? i - from + 1 : 0;
    }


    // on_placeholder(offset, length, index)
    template<typename OnPlaceholder>
    ers::Status scan(std::string_view text, OnPlaceholder&& on_placeholder) {
        if (ers::util::trim(text).empty())
            return ers::make_error(EQueryError::MalformedQuery, "Query text is empty");

        for (size_t i = 0; i < text.size();) {
            char c = text[i];
            char following = i + 1 < text.size() ? text[i + 1] : '\0';

            size_t next = npos;

            if (c == '\'' || c == '"')
                next = skip_quoted(text, i, c);
            else if (c == '-' && following == '-')
                next = skip_line_comment(text, i);
            else if (c == '/' && following == '*')
                next = skip_block_comment(text, i);
            else if (c == '$' && !(i > 0 && is_ident_char(text[i - 1]))) {
                if (ers::is_digit(following)) {
                    size_t end = i + 1;
                    while (end < text.size() && ers::is_digit(text[end]))
                        ++end;

                    auto index = ers::maybe_number<size_t>(text.substr(i + 1, end - i - 1));
                    if (!index || *index == 0 || *index > max_params) {
                        return ers::make_error(EQueryError::MalformedQuery, "Placeholder '{}' at byte {} is out of range 1..{}",
                            text.substr(i, end - i), i, max_params);
                    }

                    on_placeholder(i, end - i, *index);

                    i = end;
                    continue;
                }

                if (size_t length = tag_length(text, i)) {
                    size_t close = text.find(text.substr(i, length), i + length);
                    next = close == npos ? npos : close + length;
                } else {
                    ++i;
                    continue;
                }
            } else {
                ++i;
                continue;
            }

            if (next == npos) {
                return ers::make_error(EQueryError::MalformedQuery, "Unterminated quote, comment or dollar-quoted string at byte {}",
                    i);
            }

            i = next;
        }

        return ers::ok;
    }


    ers::Result<flux::impl::compiled_query_t> compile(const ers::DomainView& view, std::string_view key, std::string_view text) {
        flux::impl::compiled_query_t out { .text = view.share(key) };
        std::vector<bool> used(1);

        ERS_TRY(scan(text, [&](size_t offset, size_t length, size_t index) {
            out.slots.push_back({ .offset = offset, .length = length, .index = index });

            if (index > out.arity) {
                out.arity = index;
                used.resize(index + 1);
            }

            used[index] = true;
        }));

        for (size_t k = 1; k <= out.arity; ++k) {
            if (!used[k]) {
                return ers::make_error(EQueryError::MalformedQuery, "Placeholder ${} is never used",
                    k);
            }
        }


        return out;
    }

    flux::impl::prepared_t render(const flux::impl::compiled_query_t& compiled, const flux::impl::Dialect& dialect) {
        std::string rendered;
        rendered.reserve(compiled.text->size() + 8);


        size_t position = 0;

        for (const auto& slot : compiled.slots) {
            rendered.append(*compiled.text, position, slot.offset - position);
            rendered += dialect.placeholder(slot.index);

            position = slot.offset + slot.length;
        }

        rendered.append(*compiled.text, position, npos);


        return {
            .dialect = std::string(dialect.name()),
            .text = rendered == *compiled.text
                ? compiled.text
                : std::make_shared<const std::string>(std::move(rendered)),
            .arity = compiled.arity,
        };
    }
}


// Implementation --------------------------------------------------------------

// QueryDomain

ers::Status flux::impl::QueryDomain::validate(const ers::DomainPtr& built) {
    for (size_t id = 0; id < built->config().locales.size(); ++id) {
        ERS_TRY(load(ers::DomainView(built, id)).context("Locale '{}'", built->config().name_of(id)));
    }

    return ers::ok;
}


ers::Result<std::shared_ptr<const flux::impl::QueryDomain>> flux::impl::QueryDomain::load(const ers::DomainView& view) {
    std::shared_ptr<QueryDomain> out(new QueryDomain(view.domain()));

    for (auto key : view.keys(key_group)) {
        if (!key.starts_with(key_prefix))
            continue;

        auto text = view.find(key);
        if (!text)
            continue;


        auto label = key.substr(key_prefix.size());
        auto compiled = ERS_TRY(compile(view, key, *text).context("Query '{}'", label));

        out->_queries.insert_or_assign(std::string(label), std::move(compiled));
    }

    return std::shared_ptr<const QueryDomain>(std::move(out));
}


const flux::impl::compiled_query_t* flux::impl::QueryDomain::find(std::string_view label) const noexcept {
    auto it = _queries.find(label);
    return it == _queries.end() ? nullptr : &it->second;
}


// QueryStore

ers::Status flux::impl::QueryStore::attach(ers::LocaleTable& table) {
    return table.add_validator(QueryDomain::domain, &QueryDomain::validate);
}

ers::Status flux::impl::QueryStore::publish(const ers::LocaleTable& table) {
    auto previous = _current.get();
    auto config = table.config();

    query_catalog_t next { .fallback = table.options().fallback_locale };
    size_t reused = 0;

    for (size_t id = 0; id < config->locales.size(); ++id) {
        std::string name(config->name_of(id));

        auto locale = table.find(name);
        auto view = locale ? locale->find(QueryDomain::domain) : ers::none;

        if (!view)
            continue;

        if (previous) {
            auto it = previous->dialects.find(std::string_view(name));

            if (it != previous->dialects.end() && it->second->source() == view->domain()) {
                next.dialects.emplace(name, it->second);
                ++reused;
                continue;
            }
        }

        next.dialects.emplace(name, ERS_TRY(QueryDomain::load(*view)));
    }

    if (previous && reused == next.dialects.size() && reused == previous->dialects.size())
        return ers::ok;

    _current.replace(std::move(next));
    return ers::ok;
}


std::shared_ptr<const flux::impl::query_catalog_t> flux::impl::QueryStore::current() const noexcept {
    return _current.get();
}

flux::impl::QueryRef flux::impl::QueryStore::ref(std::string label) const {
    return QueryRef(*this, std::move(label));
}


// QueryRef

flux::impl::QueryRef::QueryRef(const QueryStore& store, std::string label) :
    _state(std::make_shared<state_t>(&store, std::move(label))) {
}


std::string_view flux::impl::QueryRef::label() const noexcept {
    return _state->label;
}


ers::Result<flux::impl::prepared_ptr> flux::impl::QueryRef::resolve(const Dialect& dialect) const {
    auto catalog = _state->store->current();

    if (!catalog) {
        return ers::make_error(EQueryError::NotPublished, "Query '{}'",
            _state->label);
    }


    auto cached = _state->cache.get();

    if (cached && cached->catalog == catalog && cached->dialect == dialect.name())
        return cached;


    const auto* domain = catalog->find(dialect.name());

    if (!domain) {
        return ers::make_error(EQueryError::UnknownLabel, "Query '{}': no queries for '{}'",
            _state->label, dialect.name());
    }


    const auto* compiled = domain->find(_state->label);
    
    if (!compiled) {
        return ers::make_error(EQueryError::UnknownLabel, "Query '{}' for '{}'",
            _state->label, dialect.name());
    }


    auto out = render(*compiled, dialect);
    out.catalog = std::move(catalog);


    auto fresh = std::make_shared<const prepared_t>(std::move(out));

    _state->cache.replace(fresh);
    return fresh;
}


// BoundQuery

ers::Result<flux::impl::statement_t> flux::impl::BoundQuery::to_statement(const Dialect& dialect) const {
    auto prepared = ERS_TRY(_ref.resolve(dialect));

    if (prepared->arity != _params.size()) {
        return ers::make_error(EQueryError::ArgumentMismatch,
            "Query '{}' takes {} arguments, {} given", _ref.label(), prepared->arity, _params.size());
    }

    return statement_t {
        .label  = std::string(_ref.label()),
        .text   = *prepared->text,
        .params = _params
    };
}
