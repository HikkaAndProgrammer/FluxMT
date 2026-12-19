#include "fluxmt/drivers/psql/tsquery.hpp"


// Implementation --------------------------------------------------------------

std::string flux::impl::psql::tsquery_word(std::string_view word, bool prefix) {
    std::string out = "'";

    for (const char c : word) {
        if (c == '\'' || c == '\\')
            out += c;

        out += c;
    }

    out += '\'';

    if (prefix)
        out += ":*";

    return out;
}
