#pragma once

#include <ranges>
#include <algorithm>
#include <array>
#include <chrono>
#include <concepts>
#include <cstdint>
#include <optional>
#include <type_traits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace Ganesha {
    namespace details_ {
        namespace mt = std::meta;

        consteval std::string AsString(Ogma::ConstString value) {
            return std::string{ std::string_view{ value } };
        }

        consteval bool HasAnnotation(mt::info decl, mt::info annotationType) {
            return !mt::annotations_of_with_type(decl, annotationType).empty();
        }

        consteval bool IsSpecializationOf(mt::info type, mt::info templ) {
            return mt::has_template_arguments(type) && mt::template_of(type) == templ;
        }

        consteval bool IsOptional(mt::info type) {
            return IsSpecializationOf(type, ^^std::optional);
        }

        consteval bool IsArray(mt::info type) {
            return IsSpecializationOf(type, ^^std::array);
        }

        consteval mt::info UnwrapOptional(mt::info type) {
            if (!IsOptional(type))
                return type;
            return mt::template_arguments_of(type).front();
        }

        consteval Ogma::ConstString MemberName(mt::info member) {
            Ogma::ConstString n{ mt::identifier_of(member) };
            for (const mt::info annot : mt::annotations_of_with_type(member, ^^Name))
                n = mt::extract<Name>(mt::constant_of(annot)).name;
            return n;
        }

        consteval std::string_view SqlTypeOf(mt::info type) {
            type = mt::dealias(type);
            if (type == mt::dealias(^^std::string))
                return "TEXT";
            if (mt::is_integral_type(type) || mt::is_enum_type(type)
                || type == mt::dealias(^^std::chrono::system_clock::time_point)
                || type == mt::dealias(^^std::chrono::utc_clock::time_point))
                return "INTEGER";
            if (mt::is_floating_point_type(type))
                return "REAL";
            return {};
        }

        consteval std::string ToString(std::size_t value) {
            std::string out;
            do {
                out.insert(out.begin(), static_cast<char>('0' + value % 10));
                value /= 10;
            } while (value != 0);
            return out;
        }

        struct Expansion {
            std::vector<ColumnDefinition>  columns;
            std::vector<ColumnDefinition>  keyColumns;
            std::vector<Ogma::ConstString> postModifiers;
        };

        consteval void Merge(Expansion& into, Expansion from) {
            into.columns.insert(into.columns.end(), from.columns.begin(), from.columns.end());
            into.keyColumns.insert(into.keyColumns.end(), from.keyColumns.begin(), from.keyColumns.end());
            into.postModifiers.insert(into.postModifiers.end(), from.postModifiers.begin(), from.postModifiers.end());
        }

        consteval void ExpandTypeInto(mt::info type, bool nullable, bool forceNotNull,
                                      const std::string& base, Expansion& out);

        consteval int ColumnCountOfType(mt::info type) {
            if (IsOptional(type))
                return ColumnCountOfType(mt::template_arguments_of(type).front());
            Expansion out;
            ExpandTypeInto(type, false, false, "", out);
            return static_cast<int>(out.columns.size());
        }

        template<mt::info Type>
        int BindValue(SQLite::Statement& stmt, int index, const auto& value);

        template<mt::info Member>
        int BindMember(SQLite::Statement& stmt, int index, const auto& owner) {
            namespace mt = std::meta;

            if constexpr (HasAnnotation(Member, ^^Ignore))
                return 0;
            else
                return BindValue<mt::type_of(Member)>(stmt, index, owner.[:Member:]);
        }

        template<mt::info Type>
        int BindValue(SQLite::Statement& stmt, int index, const auto& value) {
            namespace mt = std::meta;

            if constexpr (IsOptional(Type)) {
                if (!value.has_value()) {
                    const int cols{ ColumnCountOfType(mt::template_arguments_of(Type).front()) };
                    for (int i = 0; i < cols; ++i)
                        stmt.bind(index + i);
                    return cols;
                }
                return BindValue<mt::template_arguments_of(Type).front()>(stmt, index, value.value());
            }
            else if constexpr (IsArray(Type)) {
                constexpr std::size_t count{ mt::extract<std::size_t>(mt::template_arguments_of(Type)[1]) };
                int bound{ 0 };
                for (std::size_t i = 0; i < count; ++i)
                    bound += BindValue<mt::template_arguments_of(Type).front()>(stmt, index + bound, value[i]);
                return bound;
            }
            else if constexpr (mt::is_class_type(Type) && SqlTypeOf(Type).empty()) {
                int bound{ 0 };
                template for (constexpr mt::info sub : std::define_static_array(mt::nonstatic_data_members_of(Type, mt::access_context::unprivileged())))
                    bound += BindMember<sub>(stmt, index + bound, value);
                return bound;
            }
            else {
                using V = std::remove_cvref_t<decltype(value)>;

                if constexpr (std::same_as<V, std::string>)
                    stmt.bind(index, value);
                else if constexpr (std::same_as<V, std::chrono::system_clock::time_point>)
                    stmt.bind(index, static_cast<int64_t>(
                        std::chrono::duration_cast<std::chrono::seconds>(value.time_since_epoch()).count()));
                else if constexpr (std::same_as<V, std::chrono::utc_clock::time_point>)
                    stmt.bind(index, static_cast<int64_t>(std::chrono::duration_cast<std::chrono::seconds>(
                        std::chrono::clock_cast<std::chrono::system_clock>(value).time_since_epoch()).count()));
                else if constexpr (std::is_enum_v<V>)
                    stmt.bind(index, static_cast<int64_t>(value));
                else if constexpr (std::is_floating_point_v<V>)
                    stmt.bind(index, static_cast<double>(value));
                else if constexpr (std::is_integral_v<V>)
                    stmt.bind(index, static_cast<int64_t>(value));
                else
                    static_assert(false, "Ganesha: member type has no SQLite binding");
                return 1;
            }
        }

        template<mt::info Type>
        int ReadValue(SQLite::Statement& stmt, int index, auto& value);

        template<mt::info Member>
        int ReadMember(SQLite::Statement& stmt, int index, auto& owner) {
            namespace mt = std::meta;

            if constexpr (HasAnnotation(Member, ^^Ignore))
                return 0;
            else
                return ReadValue<mt::type_of(Member)>(stmt, index, owner.[:Member:]);
        }

        template<mt::info Type>
        int ReadValue(SQLite::Statement& stmt, int index, auto& value) {
            namespace mt = std::meta;

            if constexpr (IsOptional(Type)) {
                const int cols{ ColumnCountOfType(mt::template_arguments_of(Type).front()) };
                if (stmt.getColumn(index).isNull()) {
                    value.reset();
                    return cols;
                }
                return ReadValue<mt::template_arguments_of(Type).front()>(stmt, index, value.emplace());
            }
            else if constexpr (IsArray(Type)) {
                constexpr std::size_t count{ mt::extract<std::size_t>(mt::template_arguments_of(Type)[1]) };
                int bound{ 0 };
                for (std::size_t i = 0; i < count; ++i)
                    bound += ReadValue<mt::template_arguments_of(Type).front()>(stmt, index + bound, value[i]);
                return bound;
            }
            else if constexpr (mt::is_class_type(Type) && SqlTypeOf(Type).empty()) {
                int bound{ 0 };
                template for (constexpr mt::info sub : std::define_static_array(mt::nonstatic_data_members_of(Type, mt::access_context::unprivileged())))
                    bound += ReadMember<sub>(stmt, index + bound, value);
                return bound;
            }
            else {
                using V = std::remove_cvref_t<decltype(value)>;

                if constexpr (std::same_as<V, std::string>)
                    value = stmt.getColumn(index).getString();
                else if constexpr (std::same_as<V, std::chrono::system_clock::time_point>)
                    value = std::chrono::system_clock::time_point{
                        std::chrono::seconds{ stmt.getColumn(index).getInt64() } };
                else if constexpr (std::same_as<V, std::chrono::utc_clock::time_point>)
                    value = std::chrono::clock_cast<std::chrono::utc_clock>(
                        std::chrono::system_clock::time_point{
                            std::chrono::seconds{ stmt.getColumn(index).getInt64() } });
                else if constexpr (std::is_enum_v<V>)
                    value = static_cast<V>(stmt.getColumn(index).getInt64());
                else if constexpr (std::is_floating_point_v<V>)
                    value = static_cast<V>(stmt.getColumn(index).getDouble());
                else if constexpr (std::is_integral_v<V>)
                    value = static_cast<V>(stmt.getColumn(index).getInt64());
                else
                    static_assert(false, "Ganesha: member type has no SQLite binding");
                return 1;
            }
        }

        consteval std::string JoinColumnNames(const std::vector<ColumnDefinition>& cols) {
            std::string out;
            bool first{ true };
            for (const ColumnDefinition& col : cols) {
                if (!first)
                    out += ", ";
                first = false;
                out += AsString(col.name);
            }
            return out;
        }

        consteval std::string TableNameOf(mt::info table) {
            return AsString(MemberName(table));
        }

        consteval Expansion ExpandMember(mt::info member, const std::string& prefix,
            bool forceNotNull, bool parentNullable = false);

        consteval std::string ForeignKeyClause(const std::vector<ColumnDefinition>& local, mt::info target) {
            const mt::info parent{ mt::parent_of(target) };
            if (parent == mt::info{} || !mt::is_class_type(parent))
                throw std::runtime_error{ "Ganesha::references: cannot determine the table of the target member" };

            const Expansion targetExp{ ExpandMember(target, "", false) };
            if (targetExp.columns.empty())
                throw std::runtime_error{ "Ganesha::references: target member expands to no columns (is it marked ignore?)" };

            return "FOREIGN KEY (" + JoinColumnNames(local) + ") REFERENCES "
                 + TableNameOf(parent) + " (" + JoinColumnNames(targetExp.columns) + ")";
        }

        consteval void ExpandTypeInto(mt::info type, bool nullable, bool forceNotNull,
                                      const std::string& base, Expansion& out) {
            if (IsArray(type)) {
                const std::vector<mt::info> args{ mt::template_arguments_of(type) };
                const bool elemNullable{ nullable || IsOptional(args.front()) };
                const mt::info elemType{ UnwrapOptional(args.front()) };
                const std::size_t count{ mt::extract<std::size_t>(args[1]) };
                for (std::size_t i = 0; i < count; ++i)
                    ExpandTypeInto(elemType, elemNullable, forceNotNull, base + "_" + ToString(i), out);
                return;
            }

            if (mt::is_class_type(type) && SqlTypeOf(type).empty()) {
                for (const mt::info sub : mt::nonstatic_data_members_of(type, mt::access_context::unprivileged()))
                    Merge(out, ExpandMember(sub, base + "_", forceNotNull, nullable));
                return;
            }

            const std::string_view sql{ SqlTypeOf(type) };
            if (sql.empty())
                throw std::runtime_error{ "Ganesha: member '" + base + "' has no SQLite type mapping" };

            const std::string mods{ nullable && !forceNotNull ? "" : "NOT NULL" };
            out.columns.emplace_back(Ogma::ConstString{ base },
                                     Ogma::ConstString{ sql },
                                     Ogma::ConstString{ mods });
        }

        consteval Expansion ExpandMember(mt::info member, const std::string& prefix, bool forceNotNull, bool parentNullable) {
            Expansion out;

            if (HasAnnotation(member, ^^Ignore))
                return out;

            const mt::info rawType{ mt::type_of(member) };
            const bool nullable{ parentNullable || IsOptional(rawType) };
            const std::string base{ prefix + AsString(MemberName(member)) };

            ExpandTypeInto(UnwrapOptional(rawType), nullable, forceNotNull || HasAnnotation(member, ^^Id), base, out);

            if (out.columns.empty())
                return out;

            if (HasAnnotation(member, ^^Unique))
                out.postModifiers.emplace_back(
                    Ogma::ConstString{ "UNIQUE (" + JoinColumnNames(out.columns) + ")" });

            if (HasAnnotation(member, ^^Id)) {
                out.postModifiers.emplace_back(
                    Ogma::ConstString{ "PRIMARY KEY (" + JoinColumnNames(out.columns) + ")" });
                out.keyColumns = out.columns;
            }

            for (const mt::info annot : mt::annotations_of_with_type(member, ^^References))
                out.postModifiers.emplace_back(
                    Ogma::ConstString{ ForeignKeyClause(out.columns, mt::extract<References>(mt::constant_of(annot)).target) });

            return out;
        }
    }

    consteval ColumnDefinition::ColumnDefinition(std::meta::info column)
        : ColumnDefinition{
            details_::MemberName(column),
            Ogma::ConstString{ details_::SqlTypeOf(details_::UnwrapOptional(std::meta::type_of(column))) },
            Ogma::ConstString{ details_::IsOptional(std::meta::type_of(column))
                                   ? std::string{} : std::string{ "NOT NULL" } } }
    {}

    consteval ColumnDefinition::ColumnDefinition(Ogma::ConstString name, Ogma::ConstString type, Ogma::ConstString modifiers)
        : name{ name }, type{ type }, modifiers{ modifiers } {}

    consteval MemberSpec::MemberSpec(std::meta::info member) {
        details_::Expansion exp{ details_::ExpandMember(member, "", false) };

        if (!exp.columns.empty())
            { const auto sp{ std::define_static_array(std::move(exp.columns)) }; columns = { sp.data(), sp.size() }; }
        if (!exp.keyColumns.empty())
            { const auto sp{ std::define_static_array(std::move(exp.keyColumns)) }; keyColumns = { sp.data(), sp.size() }; }
        if (!exp.postModifiers.empty())
            { const auto sp{ std::define_static_array(std::move(exp.postModifiers)) }; postModifiers = { sp.data(), sp.size() }; }
    }

    consteval TableDefinition::TableDefinition(std::meta::info table) {
        namespace mt = std::meta;

        name = details_::MemberName(table);

        std::vector<MemberSpec> specs;
        for (const mt::info m : mt::nonstatic_data_members_of(table, mt::access_context::unprivileged()))
            specs.emplace_back(m);

        members = std::define_static_array(std::move(specs));
    }

    constexpr std::vector<ColumnDefinition> TableDefinition::GetColumns() const {
        return members | std::views::transform(&MemberSpec::columns) | std::views::join | std::ranges::to<std::vector>();
    }

    constexpr std::vector<ColumnDefinition> TableDefinition::GetKeyColumns() const {
        return members | std::views::transform(&MemberSpec::keyColumns) | std::views::join | std::ranges::to<std::vector>();
    }

    constexpr std::vector<Ogma::ConstString> TableDefinition::GetPostModifiers() const {
        return members | std::views::transform(&MemberSpec::postModifiers) | std::views::join | std::ranges::to<std::vector>();
    }

    consteval Ogma::ConstString TableDefinition::GenerateSchema(bool ifNotExists) const {
        std::string schema{ ifNotExists ? "CREATE TABLE IF NOT EXISTS " : "CREATE TABLE " };
        schema.append(std::string_view{ name });
        schema += " (\n";

        bool first{ true };
        const auto appendLine = [&](std::string_view line) {
            if (!first) schema += ",\n";
            first = false;
            schema.append(line);
        };

        for (const ColumnDefinition& col : GetColumns()) {
            appendLine(std::string_view{ col.name });
            schema += ' ';
            schema.append(std::string_view{ col.type });
            if (const std::string_view mods{ col.modifiers }; !mods.empty()) {
                schema += ' ';
                schema.append(mods);
            }
        }
        for (const Ogma::ConstString& pm : GetPostModifiers())
            appendLine(std::string_view{ pm });

        schema += "\n);";
        return Ogma::ConstString{ std::move(schema) };
    }

    consteval Ogma::ConstString TableDefinition::GenerateUpsert() const {
        const std::vector<ColumnDefinition> cols{ GetColumns() };
        const std::vector<ColumnDefinition> keys{ GetKeyColumns() };
        if (keys.empty())
            throw std::runtime_error{ "GenerateUpsert: table has no member annotated with Ganesha::id" };

        std::string columnList, placeholders, setList;
        for (std::size_t i = 0; i < cols.size(); ++i) {
            const std::string_view colName{ cols[i].name };
            if (i != 0) {
                columnList += ", ";
                placeholders += ", ";
            }
            columnList.append(colName);
            placeholders += '?';

            const bool isKey{ std::ranges::any_of(keys, [&colName](const ColumnDefinition& key) {
                return std::string_view{ key.name } == colName;
            }) };
            if (!isKey) {
                if (!setList.empty())
                    setList += ", ";
                setList.append(colName);
                setList += " = excluded.";
                setList.append(colName);
            }
        }

        std::string sql{ "INSERT INTO " };
        sql.append(std::string_view{ name });
        sql += " (" + columnList + ") VALUES (" + placeholders + ")\nON CONFLICT (";
        sql += details_::JoinColumnNames(keys);
        sql += setList.empty() ? ") DO NOTHING;" : ") DO UPDATE SET " + setList + ';';
        return Ogma::ConstString{ std::move(sql) };
    }

    consteval Ogma::ConstString TableDefinition::GenerateSelect() const {
        std::string sql{ "SELECT " };
        sql += details_::JoinColumnNames(GetColumns());
        sql += " FROM ";
        sql.append(std::string_view{ name });
        return Ogma::ConstString{ std::move(sql) };
    }

    template<auto... Members>
    consteval Ogma::ConstString TableDefinition::GenerateSelect() const {
        std::string sql{ "SELECT " };
        bool first{ true };
        template for (constexpr auto member : { Members... }) {
            static_assert(std::meta::is_nonstatic_data_member(member),
                          "member must be a non-static data member (^^Class::member)");
            const MemberSpec spec{ member };
            for (const ColumnDefinition& col : spec.columns) {
                if (!first) sql += ", ";
                first = false;
                sql.append(std::string_view{ col.name });
            }
        }
        sql += " FROM ";
        sql.append(std::string_view{ name });
        return Ogma::ConstString{ std::move(sql) };
    }

    template<class T>
    int Bind(SQLite::Statement& stmt, int index, const T& obj) {
        namespace mt = std::meta;

        int bound{ 0 };
        template for (constexpr mt::info m : std::define_static_array(mt::nonstatic_data_members_of(^^T, mt::access_context::unprivileged())))
            bound += details_::BindMember<m>(stmt, index + bound, obj);
        return bound;
    }

    template<std::meta::info Member>
    int Bind(SQLite::Statement& stmt, int index,
                    const typename [: std::meta::parent_of(Member) :]& obj) {
        return details_::BindMember<Member>(stmt, index, obj);
    }

    template<class T>
    int Read(SQLite::Statement& stmt, int index, T& obj) {
        namespace mt = std::meta;

        int read{ 0 };
        template for (constexpr mt::info m : std::define_static_array(mt::nonstatic_data_members_of(^^T, mt::access_context::unprivileged())))
            read += details_::ReadMember<m>(stmt, index + read, obj);
        return read;
    }

    template<std::meta::info Member>
    int Read(SQLite::Statement& stmt, int index,
                    typename [: std::meta::parent_of(Member) :]& obj) {
        return details_::ReadMember<Member>(stmt, index, obj);
    }
}
