#pragma once
#include <meta>
#include <optional>
#include <string_view>
#include <type_traits>
#include <Thoth/ThothError.hpp>

#include "Thoth/Utils/Optional.hpp"

namespace CrExtractor::Utils {
    template<class T>
        requires std::is_enum_v<T>
    constexpr std::expected<std::string_view, Thoth::ThothError> EnumToStr(T e) {
        template for (constexpr auto member : std::define_static_array(std::meta::enumerators_of(^^T)))
            if (e == [: member :])
                return std::meta::identifier_of(member);

        return Thoth::ThothUnex{ Thoth::GenericError{ "enum value not found" } };
    }

    template<class T, std::ranges::forward_range R>
        requires std::is_enum_v<T>
    constexpr std::expected<T, Thoth::ThothError> StrToEnum(R&& str) {
        template for (constexpr auto member : std::define_static_array(std::meta::enumerators_of(^^T)))
            if (std::ranges::equal(std::meta::identifier_of(member), str, &Thoth::String::CaseInsensitiveCompare))
                return [: member :];

        return Thoth::ThothUnex{ Thoth::GenericError{ "enum value not found" } };
    }

    inline Thoth::ThothResult<int> ParseInt(const Thoth::NJson::Json& j) {
        return std::invoke(Num, j).and_then(I64).transform([](const int64_t i){ return static_cast<int>(i); });
    }

    template<class T, class ... E>
    Thoth::ThothResult<std::optional<T>> Recover(Thoth::ThothError err) {
        if ((err.Is<E>() || ...)) return std::nullopt;
        return std::unexpected{ std::move(err) };
    }

    template<class T>
    Thoth::ThothResult<std::optional<T>> RecoverAbsent(Thoth::ThothError err) {
        return Recover<T, Thoth::NJson::JsonGetError, Thoth::NJson::JsonFindError>(std::move(err));
    }

    template<class T>
    Thoth::ThothResult<std::optional<T>> RecoverIfNull(Thoth::ThothError err) {
        using Thoth::NJson::JsonWrongTypeError;
        if (err.Ensure<JsonWrongTypeError>().transform([](auto e) { return e.idxGot; }) == 0)
            return std::nullopt;
        return std::unexpected{ std::move(err) };
    }
}
