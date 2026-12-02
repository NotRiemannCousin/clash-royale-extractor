#include <CrExtractor/Card.hpp>
#include <CrExtractor/Utils.hpp>

#include <Thoth/NJson/Json.hpp>

#include <Thoth/Utils/Expected.hpp>

namespace NJ = Thoth::NJson;
namespace rg = std::ranges;
namespace vs = std::views;

using namespace CrExtractor::Utils;

namespace {
    constexpr std::string_view buildings[] {
        "Barbarian Hut", "Bomb Tower", "Cannon", "Elixir Collector", "Goblin Cage",
        "Goblin Drill", "Goblin Hut", "Inferno Tower", "Mortar", "Tesla",
        "Tombstone", "X-Bow",
    };
    constexpr std::string_view spells[] {
        "Arrows", "Barbarian Barrel", "Clone", "Earthquake", "Fireball",
        "Freeze", "Giant Snowball", "Goblin Barrel", "Goblin Curse",
        "Graveyard", "Lightning", "Mirror", "Poison", "Rage", "Rocket",
        "Royal Delivery", "The Log", "Tornado", "Vines", "Void", "Zap",
    };
    constexpr std::string_view supports[] {
        "Cannoneer", "Dagger Duchess", "Royal Chef", "Tower Princess"
    };
}

namespace CrExtractor {
    std::expected<Card, Thoth::ThothError> ParseCard(const NJ::Json& obj) {
        auto cardVals{ Thoth::Utils::TupleOrFirstFail(
            obj.GetCopyOrError("id")    .and_then(Num).and_then(&NJ::Number::ExpectUI64),
            obj.GetCopyOrError("name")  .and_then(Str),
            obj.GetCopyOrError("rarity").and_then(Str).and_then([](auto rarity){ return Utils::StrToEnum<Card::RarityEnum>(rarity); }),
            obj.GetCopyOrError("elixirCost")    .and_then(ParseInt).transform(toOptional).or_else(RecoverAbsent<int>),
            obj.GetCopyOrError("evolutionLevel").and_then(ParseInt).transform(toOptional).or_else(RecoverAbsent<int>)
        ) };
        if (!cardVals) return std::unexpected{ std::move(cardVals).error() };
        auto [id, name, rarity, elixirCost, evolutionLevel]{ std::move(*cardVals) };

        const auto modifier{ static_cast<Card::VariantEnum>(evolutionLevel.value_or(0)) };
        auto nameStr{ std::move(name) | rg::to<std::string>() };

        if (modifier == Card::VariantEnum::Evo ) nameStr = "Evo "  + nameStr;
        if (modifier == Card::VariantEnum::Hero) nameStr = "Hero " + nameStr;

        Card card{
            .key            = { .id = id, .variant = modifier },
            .name           = nameStr,
            .rarity         = rarity,
            .elixirCost     = elixirCost.value_or(0),
        };

        if (rg::contains(buildings, card.name))
            card.type = Card::TypeEnum::Building;
        else if (rg::contains(spells, card.name))
            card.type = Card::TypeEnum::Spell;
        else if (rg::contains(supports, card.name))
            card.type = Card::TypeEnum::Support;

        return card;
    }
}