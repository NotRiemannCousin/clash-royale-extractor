    #pragma once

    #include <optional>
    #include <string>

    #include <Thoth/ThothError.hpp>

    #include <Ganesha/_base.hpp>

    namespace CrExtractor {

        //! leagueStatistics.currentSeason
        struct CurrentSeason {
            int trophies{};
            std::optional<int> bestTrophies;
            std::optional<int> rank;
        };

        //! leagueStatistics.previousSeason
        struct PreviousSeason {
            std::string id;
            int trophies{};
            std::optional<int> bestTrophies;
            std::optional<int> rank;
        };

        //! leagueStatistics.bestSeason
        struct BestSeason {
            std::string id;
            int trophies{};
            std::optional<int> rank;
        };

        //! currentPathOfLegendSeasonResult / lastPathOfLegendSeasonResult / bestPathOfLegendSeasonResult
        struct PathOfLegend {
            int leagueNumber{};
            int trophies{};
            std::optional<int> rank; // null when >10k
        };

        struct Player {
            [[ =Ganesha::id ]] std::string tag;
            std::string name;

            int trophies{};
            int bestTrophies{};

            int wins{};
            int losses{};
            int battleCount{};
            int threeCrownWins{};


            std::optional<CurrentSeason>  currentSeason;       // "leagueStatistics.currentSeason"
            std::optional<PreviousSeason> previousSeason;      // "leagueStatistics.previousSeason"
            std::optional<BestSeason>     bestSeason;          // "leagueStatistics.bestSeason"

            std::optional<PathOfLegend> currentPathOfLegend; // "currentPathOfLegendSeasonResult"
            std::optional<PathOfLegend> lastPathOfLegend;    // "lastPathOfLegendSeasonResult"
            std::optional<PathOfLegend> bestPathOfLegend;    // "bestPathOfLegendSeasonResult"

            std::optional<int> legacyTrophyRoadHighScore;
        };

        struct PlayerVisited {
            [[ =Ganesha::id ]] std::string tag{}; // mirroring Battle tag
        };

        std::expected<Player, Thoth::ThothError> ParsePlayer(const Thoth::NJson::Json& json);
    }
