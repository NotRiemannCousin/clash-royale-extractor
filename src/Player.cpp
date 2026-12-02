#include <CrExtractor/Player.hpp>
#include <CrExtractor/Utils.hpp>

#include <Thoth/NJson/Json.hpp>
#include <Thoth/Utils/Expected.hpp>

namespace NJ = Thoth::NJson;
namespace TU = Thoth::Utils;
namespace rg = std::ranges;

using namespace CrExtractor::Utils;

namespace CrExtractor {
    namespace {
        template<class T>
        std::expected<std::optional<T>, Thoth::ThothError> ParseLeagueSeason(const std::optional<NJ::Json>& obj) {
            if (!obj || obj->IsOf<NJ::Null>()) return std::nullopt;
            T league{};

            if constexpr (requires { T::id; }) {
                if (auto id{ obj->GetCopyOrError("id").and_then(Str).transform(rg::to<std::string>()) })
                    league.id = std::move(*id);
                else return std::unexpected{ std::move(id).error() };
            }

            if constexpr (requires { T::bestTrophies; }) {
                if (auto bestTrophies{ obj->GetCopyOrError("bestTrophies").and_then(ParseInt).transform(toOptional)
                                                        .or_else(RecoverAbsent<int>).or_else(RecoverIfNull<int>) })
                    league.bestTrophies = *bestTrophies;
                else return std::unexpected{ std::move(bestTrophies).error() };
            }

            auto tuple{ TU::TupleOrFirstFail(
                obj->GetCopyOrError("trophies").and_then(ParseInt),
                obj->GetCopyOrError("rank").and_then(ParseInt).transform(toOptional)
                        .or_else(RecoverAbsent<int>).or_else(RecoverIfNull<int>)
            ) };
            if (!tuple) return std::unexpected{ std::move(tuple).error() };
            auto [trophies, rank]{ std::move(*tuple) };
            league.trophies = trophies;
            league.rank     = rank;
            return league;
        }

        std::expected<std::optional<PathOfLegend>, Thoth::ThothError> ParsePathOfLegend(const std::optional<NJ::Json>& obj) {
            if (!obj || obj->IsOf<NJ::Null>()) return std::nullopt;

            auto tuple{ TU::TupleOrFirstFail(
                obj->GetCopyOrError("leagueNumber").and_then(ParseInt),
                obj->GetCopyOrError("trophies")    .and_then(ParseInt),
                obj->GetCopyOrError("rank").and_then(ParseInt)
                .transform(toOptional).or_else(RecoverAbsent<int>).or_else(RecoverIfNull<int>)
            ) };
            if (!tuple) return std::unexpected{ std::move(tuple).error() };
            auto [leagueNumber, trophies, rank]{ std::move(*tuple) };
            return PathOfLegend{ leagueNumber, trophies, rank };
        }
    }

    std::expected<Player, Thoth::ThothError> ParsePlayer(const NJ::Json& json) {
        auto tuple{ TU::TupleOrFirstFail(
            json.GetOrError("tag")           .and_then(Str).transform(rg::to<std::string>()),
            json.GetOrError("name")          .and_then(Str).transform(rg::to<std::string>()),
            json.GetCopyOrError("trophies")      .and_then(ParseInt),
            json.GetCopyOrError("bestTrophies")  .and_then(ParseInt),
            json.GetCopyOrError("wins")          .and_then(ParseInt),
            json.GetCopyOrError("losses")        .and_then(ParseInt),
            json.GetCopyOrError("battleCount")   .and_then(ParseInt),
            json.GetCopyOrError("threeCrownWins").and_then(ParseInt),
            ParseLeagueSeason<CurrentSeason >(json.FindCopy({{ "leagueStatistics", "currentSeason"  }})),
            ParseLeagueSeason<PreviousSeason>(json.FindCopy({{ "leagueStatistics", "previousSeason" }})),
            ParseLeagueSeason<BestSeason    >(json.FindCopy({{ "leagueStatistics", "bestSeason"     }})),
            ParsePathOfLegend(json.GetCopy("currentPathOfLegendSeasonResult")),
            ParsePathOfLegend(json.GetCopy("lastPathOfLegendSeasonResult")),
            ParsePathOfLegend(json.GetCopy("bestPathOfLegendSeasonResult")),
            json.GetCopyOrError("legacyTrophyRoadHighScore").and_then(ParseInt)
                    .transform(toOptional).or_else(RecoverAbsent<int>).or_else(RecoverIfNull<int>)
        ) };
        if (!tuple) return std::unexpected{ std::move(tuple).error() };

        auto [tag, name, trophies, bestTrophies, wins, losses, battleCount, threeCrownWins, currentSeason,
            previousSeason, bestSeason, currentPol, lastPol, bestPol, legacyHighScore]{ std::move(*tuple) };

        return Player{
            .tag                       { std::move(tag) },
            .name                      { std::move(name) },
            .trophies                  { trophies },
            .bestTrophies              { bestTrophies },
            .wins                      { wins },
            .losses                    { losses },
            .battleCount               { battleCount },
            .threeCrownWins            { threeCrownWins },
            .currentSeason             { currentSeason },
            .previousSeason            { std::move(previousSeason) },
            .bestSeason                { std::move(bestSeason) },
            .currentPathOfLegend       { currentPol },
            .lastPathOfLegend          { lastPol },
            .bestPathOfLegend          { bestPol },
            .legacyTrophyRoadHighScore { legacyHighScore }
        };
    }
}