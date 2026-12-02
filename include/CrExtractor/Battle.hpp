#pragma once

#include <optional>
#include <string>
#include <vector>

#include <Thoth/ThothError.hpp>

#include <CrExtractor/Card.hpp>

namespace CrExtractor {

    struct Battle {
        enum class TypeEnum { PathOfLegend, PvP };

        [[ =Ganesha::id ]] std::string key{}; // Priority KEY -> smaller tag + "$" + bigger tag + "$" + battleTime
        TypeEnum type{};
        std::chrono::utc_clock::time_point battleTime{};
    };

    struct BattlePlayer {
        struct Key {
            [[ =Ganesha::References{ ^^Battle::key } ]] std::string battle{};
            std::string tag{};
        };

        [[ =Ganesha::id ]] Key key{};

        std::optional<int> startingTrophies{};
        std::optional<int> trophyChange{};

        int crowns{};
        double elixirLeaked{};

        int                kingTowerHitPoints{};
        std::array<int, 2> princessTowersHitPoints{};

        std::array<Card::Key, 8> deck{};
    };


    struct ParsedBattle {
        Battle                       battle{};
        std::array<BattlePlayer, 2>  players{};
    };

    std::expected<ParsedBattle, Thoth::ThothError> ParseBattle(const Thoth::NJson::Json& json);
}
