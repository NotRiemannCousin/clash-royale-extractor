#pragma once

#include <optional>
#include <string>

#include <Thoth/ThothError.hpp>

#include <Ganesha/_base.hpp>

namespace CrExtractor {
    struct Card {
        enum class VariantEnum { Normal, Evo, Hero };
        enum class TypeEnum    { Troop, Spell, Building, Support };
        enum class RarityEnum  { Common, Rare, Epic, Legendary, Champion };

        struct Key {
            uint64_t id{};          // "id"
            VariantEnum variant{};  // "evolutionLevel"
        };

        [[ =Ganesha::id ]] Key key{};

        std::string name{};

        TypeEnum   type{};
        RarityEnum rarity{};

        int elixirCost;
    };

    std::expected<Card, Thoth::ThothError> ParseCard(const Thoth::NJson::Json& json);
}
