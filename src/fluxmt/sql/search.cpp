#include "fluxmt/sql/search.hpp"


// Implementation --------------------------------------------------------------

std::string flux::impl::like_pattern(std::string_view text, ELike kind) {
    std::string out;
    out.reserve(text.size() + 2);

    if (kind == ELike::Contains || kind == ELike::Suffix)
        out += '%';

    for (const char c : text) {
        if (c == '\\' || c == '%' || c == '_')
            out += '\\';

        out += c;
    }

    if (kind == ELike::Contains || kind == ELike::Prefix)
        out += '%';

    return out;
}
