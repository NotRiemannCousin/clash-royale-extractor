#pragma once
#include "_base.hpp"

namespace Ganesha {
    template<class T>
    void Database::CreateSchema() {
        constexpr TableDefinition def{ ^^T };
        m_db->exec(std::string{ std::string_view{ def.GenerateSchema(true) } });
    }

    template<class T>
    std::int64_t Database::Upsert(const T& value) {
        constexpr TableDefinition def{ ^^T };
        SQLite::Statement stmt{ *m_db, std::string{ std::string_view{ def.GenerateUpsert() } } };

        Bind(stmt, 1, value);
        stmt.exec();

        return m_db->getLastInsertRowid();
    }

    template<class T>
    void Database::UpsertList(const std::vector<T>& list) {
        constexpr TableDefinition def{ ^^T };
        SQLite::Statement stmt{ *m_db, std::string{ std::string_view{ def.GenerateUpsert() } } };

        SQLite::Transaction transaction{ *m_db };
        for (const T& value : list) {
            stmt.reset();
            Bind(stmt, 1, value);
            stmt.exec();
        }
        transaction.commit();
    }

    template<class T>
    std::vector<T> Database::Get() const {
        constexpr TableDefinition def{ ^^T };
        SQLite::Statement stmt{ *m_db, std::string{ std::string_view{ def.GenerateSelect() } } };

        std::vector<T> rows;
        while (stmt.executeStep()) {
            T& row{ rows.emplace_back() };
            Read(stmt, 0, row);
        }
        return rows;
    }

    template<class T, auto... Ts>
        requires (sizeof...(Ts) > 0)
    std::vector<std::string> Database::Get() const {
        constexpr TableDefinition def{ ^^T };
        SQLite::Statement stmt{ *m_db, std::string{ std::string_view{ def.GenerateSelect<Ts...>() } } };

        std::vector<std::string> values;
        while (stmt.executeStep())
            for (int i = 0; i < stmt.getColumnCount(); ++i)
                values.push_back(stmt.getColumn(i).getString());
        return values;
    }

    template<class T>
    std::int64_t Database::Count() const {
        constexpr TableDefinition def{ ^^T };
        constexpr Ogma::ConstString query{ [&] consteval {
            std::string sql{ "SELECT COUNT(*) FROM " };
            sql.append(std::string_view{ def.name });
            return Ogma::ConstString{ std::move(sql) };
        }() };

        SQLite::Statement stmt{ *m_db, std::string{ std::string_view{ query } } };
        stmt.executeStep();
        return stmt.getColumn(0).getInt64();
    }
}
