#include <spanstream>

#include <CrExtractor/Battle.hpp>
#include <CrExtractor/Utils.hpp>

#include <Thoth/NJson/Json.hpp>
#include <Thoth/Utils/Expected.hpp>

#include <Hermes/Utils/UntilMatch.hpp>

namespace NJ = Thoth::NJson;
namespace TU = Thoth::Utils;
namespace rg = std::ranges;
namespace vs = std::views;

using namespace CrExtractor::Utils;

namespace CrExtractor {
    namespace {
        std::optional<std::chrono::utc_clock::time_point> ParseBattleTime(std::string_view battleTime) {
            std::ispanstream stream{ std::span{ battleTime.data(), battleTime.size() } };

            std::chrono::sys_time<std::chrono::milliseconds> tp;
            stream >> std::chrono::parse("%Y%m%dT%H%M%SZ", tp);

            if (stream.fail() || stream.peek() != std::char_traits<char>::eof())
                return std::nullopt;

            return std::chrono::clock_cast<std::chrono::utc_clock>(tp);
        }

        std::expected<Card::Key, Thoth::ThothError> ParseDeckCard(const NJ::Json& obj) {
            const auto fakeRarity{ std::string{ EnumToStr(Card::RarityEnum{}).value() } };

            NJ::Json fakeRarityCard{ obj };
            (*fakeRarityCard.As<NJ::Object>())["rarity"] = fakeRarity;

            return ParseCard(fakeRarityCard).transform([](const auto& r){ return r.key; });
        }

        std::expected<std::array<Card::Key, 8>, Thoth::ThothError> ParseDeck(const NJ::Json& arr) {
            auto cards{ arr | vs::transform(ParseDeckCard) | TU::collect };
            if (!cards)
                return std::unexpected{ std::move(cards).error() };
            if (cards->size() != 8)
                return Thoth::ThothUnex{ Thoth::GenericError{ "battle deck must have exactly 8 cards" } };

            std::array<Card::Key, 8> deck{};
            rg::move(*cards, deck.begin());
            return deck;
        }

        std::expected<std::array<int, 2>, Thoth::ThothError> ParsePrincessHitPoints(const NJ::Json& json) {
            if (json.IsOf<NJ::Null>()) return {};

            return (json | vs::transform(ParseInt) | TU::collect)
                    .transform([](std::vector<int> nums) {
                        auto arr{ Hermes::Utils::ExtractTo<std::array<int, 2>>(nums) };
                        rg::sort(arr, std::greater{});
                        return arr;
                    });
        }

        std::expected<BattlePlayer, Thoth::ThothError> ParsePlayerInfo(const NJ::Json& obj) {
            auto tuple{ TU::TupleOrFirstFail(
                obj.GetCopyOrError("tag").and_then(Str).transform(rg::to<std::string>()),
                obj.GetCopyOrError("startingTrophies").and_then(ParseInt)
                        .transform(toOptional).or_else(RecoverAbsent<int>),
                obj.GetCopyOrError("trophyChange")    .and_then(ParseInt)
                        .transform(toOptional).or_else(RecoverAbsent<int>),
                obj.GetCopyOrError("crowns")          .and_then(ParseInt),
                obj.GetCopyOrError("elixirLeaked")    .and_then(Num).transform(&NJ::Number::AsFloat),
                obj.GetCopyOrError("kingTowerHitPoints")     .and_then(ParseInt).transform(toOptional).or_else(RecoverIfNull<int>),
                obj.GetCopyOrError("princessTowersHitPoints").and_then(ParsePrincessHitPoints),
                obj.GetCopyOrError("cards")                  .and_then(ParseDeck)
            ) };
            if (!tuple) return std::unexpected{ std::move(tuple).error() };
            auto [tag, startingTrophies, trophyChange, crowns, elixirLeaked,
                kingTowerHitPoints, princessTowersHitPoints, deck]{ std::move(*tuple) };

            return BattlePlayer{
                .key                     { .tag{ std::move(tag) } },
                .startingTrophies        { startingTrophies },
                .trophyChange            { trophyChange },
                .crowns                  { crowns },
                .elixirLeaked            { elixirLeaked },
                .kingTowerHitPoints      { kingTowerHitPoints.value_or(0) },
                .princessTowersHitPoints { princessTowersHitPoints },
                .deck                    { deck }
            };
        }
    }

    std::expected<ParsedBattle, Thoth::ThothError> ParseBattle(const NJ::Json& obj) {
        constexpr auto toTypeEnum{ [](const auto& type){ return Utils::StrToEnum<Battle::TypeEnum>(type); } };

        auto tuple{ TU::TupleOrFirstFail(
            obj.GetOrError("type")      .and_then(Str).and_then(toTypeEnum),
            obj.GetOrError("battleTime").and_then(Str).transform(rg::to<std::string>()),
            obj.FindCopyOrError({{ "team"    , 0 }}).and_then(ParsePlayerInfo),
            obj.FindCopyOrError({{ "opponent", 0 }}).and_then(ParsePlayerInfo)
        ) };

        if (!tuple) return std::unexpected{ std::move(tuple).error() };
        auto [type, battleTimeStr, team, opponent]{ std::move(*tuple) };
        auto battleTime{ ParseBattleTime(battleTimeStr) };
        if (!battleTime)
            return Thoth::ThothUnex{ Thoth::GenericError{ "invalid battleTime" } };

        auto key{ rg::lexicographical_compare(team.key.tag, opponent.key.tag)
                ? team.key.tag + "$" + opponent.key.tag + "$" + battleTimeStr
                : opponent.key.tag + "$" + team.key.tag + "$" + battleTimeStr
        };

        team.key.battle     = key;
        opponent.key.battle = key;

        return ParsedBattle{
            .battle  { .key{ std::move(key) }, .type{ type }, .battleTime{ *battleTime } },
            .players { std::move(team), std::move(opponent) }
        };
    }
}


