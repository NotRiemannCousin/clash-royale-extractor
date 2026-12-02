#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include <SQLiteCpp/SQLiteCpp.h>
#include <Ganesha/_base.hpp>

namespace Ganesha {

    struct Database {
        explicit Database(std::filesystem::path path);
        ~Database();

        Database(const Database&)            = delete;
        Database& operator=(const Database&) = delete;

        template<class T>
        void CreateSchema();

        template<class T>
        std::int64_t Upsert(const T& value);

        template<class T>
        void UpsertList(const std::vector<T>& list);

        template<class T>
        [[nodiscard]] std::vector<T> Get() const;

        template<class T, auto... Ts>
            requires (sizeof...(Ts) > 0)
        [[nodiscard]] std::vector<std::string> Get() const;

        template<class T>
        [[nodiscard]] std::int64_t Count() const;

        SQLite::Statement Exec(const std::string& sql);

    private:

        std::filesystem::path m_path;
        std::unique_ptr<SQLite::Database> m_db;
    };

}

#include <Ganesha/Database.tpp>
