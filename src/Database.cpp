#include <Ganesha/Database.hpp>

namespace Ganesha {

    Database::Database(std::filesystem::path path)
        : m_path{ std::move(path) }
        , m_db{ std::make_unique<SQLite::Database>(m_path.string(), SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE) } {
        m_db->exec("PRAGMA foreign_keys = ON; PRAGMA journal_mode = WAL; PRAGMA synchronous = NORMAL;");
    }

    Database::~Database() = default;

    SQLite::Statement Database::Exec(const std::string& sql) {
        return SQLite::Statement{ *m_db, sql };
    }
}
