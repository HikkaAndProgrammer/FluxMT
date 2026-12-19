#pragma once

// std
#include <concepts>
#include <ranges>
#include <string>
#include <string_view>


namespace flux::impl::psql {
    std::string tsquery_word(std::string_view word, bool prefix = true);


    template<std::ranges::input_range R>
        requires std::convertible_to<std::ranges::range_reference_t<R>, std::string_view>
    std::string tsquery_words(R&& words, std::string_view joiner = " & ", bool prefix = true) {
        std::string out;

        for (const auto& it : words) {
            std::string_view word = it;

            if (word.empty())
                continue;

            if (!out.empty())
                out += joiner;

            out += tsquery_word(word, prefix);
        }

        return out;
    }
}
