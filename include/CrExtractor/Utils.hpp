#pragma once
#include <string_view>
#include <type_traits>

#include <Thoth/ThothError.hpp>

#include <Thoth/NJson/Json.hpp>

namespace CrExtractor::Utils {
    template<class T>
        requires std::is_enum_v<T>
    constexpr std::expected<std::string_view, Thoth::ThothError> EnumToStr(T e);

    template<class T, std::ranges::forward_range R>
        requires std::is_enum_v<T>
    constexpr std::expected<T, Thoth::ThothError> StrToEnum(R&& str);

    constexpr auto toOptional{ [](auto val) { return std::optional{ std::move(val) }; } };

    constexpr auto Str{ &Thoth::NJson::Json::EnsureCpyOrError<Thoth::NJson::String> };
    constexpr auto Num{ &Thoth::NJson::Json::EnsureCpyOrError<Thoth::NJson::Number> };

    constexpr auto I64{ &Thoth::NJson::Number::ExpectI64  };
    constexpr auto U64{ &Thoth::NJson::Number::ExpectUI64 };

    Thoth::ThothResult<int> ParseInt(const Thoth::NJson::Json& j);

    template<class T, class... E>
    Thoth::ThothResult<std::optional<T>> Recover(Thoth::ThothError err);

    template<class T>
    Thoth::ThothResult<std::optional<T>> RecoverAbsent(Thoth::ThothError err);

    template<class T>
    Thoth::ThothResult<std::optional<T>> RecoverIfNull(Thoth::ThothError err);
}

#include <CrExtractor/Utils.tpp>