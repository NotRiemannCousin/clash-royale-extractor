#pragma once

#include <span>
#include <string>
#include <vector>
#include <meta>

#include <Ogma/Utils.hpp>

#include <SQLiteCpp/Statement.h>
#include <SQLiteCpp/Column.h>


namespace Ganesha {

    struct Unique {};
    inline constexpr Unique unique{};

    struct Ignore {};
    inline constexpr Ignore ignore{};

    struct Id {};
    inline constexpr Id id{};

    struct Name {
        Ogma::ConstString name;
    };
    inline constexpr Name name{};

    struct References {
        std::meta::info target{};
    };

    struct ColumnDefinition {
        Ogma::ConstString name;
        Ogma::ConstString type;
        Ogma::ConstString modifiers;

        explicit consteval ColumnDefinition(std::meta::info column);
        consteval ColumnDefinition(Ogma::ConstString name, Ogma::ConstString type, Ogma::ConstString modifiers);
    };

    template<class T>
    struct StaticSpan {
        const T*    ptr{};
        std::size_t count{};

        constexpr const T* begin() const noexcept { return ptr; }
        constexpr const T* end()   const noexcept { return ptr + count; }
        constexpr std::size_t size()  const noexcept { return count; }
        constexpr bool        empty() const noexcept { return count == 0; }
    };

    struct MemberSpec {
        StaticSpan<ColumnDefinition>  columns;
        StaticSpan<ColumnDefinition>  keyColumns;
        StaticSpan<Ogma::ConstString> postModifiers;

        explicit consteval MemberSpec(std::meta::info member);
    };

    struct TableDefinition {
        Ogma::ConstString name;
        std::span<const MemberSpec> members;

        explicit consteval TableDefinition(std::meta::info table);

        constexpr std::vector<ColumnDefinition>  GetColumns() const;
        constexpr std::vector<ColumnDefinition>  GetKeyColumns() const;
        constexpr std::vector<Ogma::ConstString> GetPostModifiers() const;

        consteval Ogma::ConstString GenerateSchema(bool ifNotExists = false) const;
        consteval Ogma::ConstString GenerateUpsert() const;
        consteval Ogma::ConstString GenerateSelect() const;

        template<auto... Members>
        consteval Ogma::ConstString GenerateSelect() const;
    };

    template<class T>
    int Bind(SQLite::Statement& stmt, int index, const T& obj);

    template<std::meta::info Member>
    int Bind(SQLite::Statement& stmt, int index,
                    const typename [: std::meta::parent_of(Member) :]& obj);

    template<class T>
    int Read(SQLite::Statement& stmt, int index, T& obj);

    template<std::meta::info Member>
    int Read(SQLite::Statement& stmt, int index,
                    typename [: std::meta::parent_of(Member) :]& obj);
}

#include <Ganesha/_base.tpp>
