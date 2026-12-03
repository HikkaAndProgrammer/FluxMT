#include "fluxmt/drivers/valkey/executor.hpp"

// std
#include <charconv>
#include <format>
#include <stdexcept>
#include <string_view>


// Implementation --------------------------------------------------------------

std::vector<flux::Value> flux::impl::valkey::to_argv(const statement_t& statement) {
    std::vector<Value> out;
    std::string_view text = statement.text;

    while (true) {
        const auto start = text.find_first_not_of(' ');
        if (start == std::string_view::npos)
            break;

        text.remove_prefix(start);

        auto end = text.find(' ');
        auto token = text.substr(0, end);
        text.remove_prefix(token.size());

        if (token.size() > 1 && token.front() == '$') {
            size_t index = 0;
            const auto [ptr, ec] = std::from_chars(token.data() + 1, token.data() + token.size(), index);

            if (ec != std::errc {} || ptr != token.data() + token.size() || index == 0 || index > statement.params.size()) {
                throw std::invalid_argument(std::format("'{}' does not name a parameter",
                    token));
            }

            out.push_back(statement.params[index - 1]);
        } else {
            out.emplace_back(std::string(token));
        }
    }

    if (out.empty())
        throw std::invalid_argument("empty command");

    return out;
}

flux::impl::valkey::reply_t flux::impl::valkey::execute(transaction_base& tx, const statement_t& statement) {
    auto argv = to_argv(statement);
    std::string_view name;

    if (const auto* text = argv.front().get_if<std::string>())
        name = *text;

    return make_reply(tx.exec(argv), name);
}
