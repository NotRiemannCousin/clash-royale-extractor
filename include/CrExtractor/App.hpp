#pragma once

#include <expected>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

#include <Ogma/Parser.hpp>

namespace CrExtractor {
    constexpr std::string_view baseEndpoint{ "https://api.clashroyale.com/v1/{}" };

    struct [[ =Ogma::AppInfo{ "CrExtractor", "0.2",
        "Extracts Clash Royale battles (Ultimate Champion ladder) and "
        "player data from the official API into a SQLite database." } ]]
    App {
        [[ =Ogma::Arg{ "path", "The path to the database file." }, =Ogma::fileOnly ]]
        std::optional<std::filesystem::path> path{ "./cr_extractor.db" };

        [[ =Ogma::Arg{ "player-count", "The number of extra players to search (excluding the top 1000)." } ]]
        std::optional<size_t> playerCount{ 2500 };


        std::expected<int, std::string> operator()() const;
    };
}
