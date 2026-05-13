#ifndef DATA_MANAGER_HPP
#define DATA_MANAGER_HPP

#include <string>
#include <vector>
#include <sqlite3.h>
#include <Logger/logstrategy.h>
#include "comm/comm.hpp"

namespace ns_ai_access
{

    class DataManager
    {
    public:
        DataManager()
            : _db(nullptr)
        {
        }

        DataManager(const DataManager&) = delete;
        DataManager& operator=(const DataManager&) = delete;

        ~DataManager()
        {
            if (_db)
            {
                sqlite3_close(_db);
                _db = nullptr;
            }
        }

        bool Initialize(const std::string& db_path)
        {
            if (sqlite3_open(db_path.c_str(), &_db) != SQLITE_OK)
            {
                logger(ns_log::ERROR) << "DataManager: Failed to open database: " << db_path;
                _db = nullptr;
                return false;
            }

            const char* pragma_wal = "PRAGMA journal_mode=WAL;";
            if (sqlite3_exec(_db, pragma_wal, nullptr, nullptr, nullptr) != SQLITE_OK)
            {
                logger(ns_log::ERROR) << "DataManager: Failed to set WAL mode";
                sqlite3_close(_db);
                _db = nullptr;
                return false;
            }

            const char* pragma_fk = "PRAGMA foreign_keys=ON;";
            if (sqlite3_exec(_db, pragma_fk, nullptr, nullptr, nullptr) != SQLITE_OK)
            {
                logger(ns_log::ERROR) << "DataManager: Failed to enable foreign keys";
                sqlite3_close(_db);
                _db = nullptr;
                return false;
            }

            const char* create_users = R"(
                CREATE TABLE IF NOT EXISTS users (
                    id TEXT PRIMARY KEY,
                    username TEXT NOT NULL UNIQUE,
                    password_hash TEXT NOT NULL,
                    created_at INTEGER NOT NULL
                );
            )";
            if (sqlite3_exec(_db, create_users, nullptr, nullptr, nullptr) != SQLITE_OK)
            {
                logger(ns_log::ERROR) << "DataManager: Failed to create users table";
                sqlite3_close(_db);
                _db = nullptr;
                return false;
            }

            const char* create_sessions = R"(
                CREATE TABLE IF NOT EXISTS sessions (
                    id TEXT PRIMARY KEY,
                    user_id TEXT NOT NULL DEFAULT 'default_user',
                    model_name TEXT NOT NULL,
                    provider TEXT NOT NULL,
                    created_at INTEGER NOT NULL,
                    updated_at INTEGER NOT NULL,
                    FOREIGN KEY (user_id) REFERENCES users(id)
                );
            )";
            if (sqlite3_exec(_db, create_sessions, nullptr, nullptr, nullptr) != SQLITE_OK)
            {
                logger(ns_log::ERROR) << "DataManager: Failed to create sessions table";
                sqlite3_close(_db);
                _db = nullptr;
                return false;
            }

            const char* create_messages = R"(
                CREATE TABLE IF NOT EXISTS messages (
                    id TEXT PRIMARY KEY,
                    session_id TEXT NOT NULL,
                    role TEXT NOT NULL,
                    content TEXT NOT NULL,
                    timestamp INTEGER NOT NULL,
                    FOREIGN KEY (session_id) REFERENCES sessions(id) ON DELETE CASCADE
                );
            )";
            if (sqlite3_exec(_db, create_messages, nullptr, nullptr, nullptr) != SQLITE_OK)
            {
                logger(ns_log::ERROR) << "DataManager: Failed to create messages table";
                sqlite3_close(_db);
                _db = nullptr;
                return false;
            }

            const char* insert_default_user = R"(
                INSERT OR IGNORE INTO users(id, username, password_hash, created_at)
                VALUES('default_user', 'default', '', 0);
            )";
            if (sqlite3_exec(_db, insert_default_user, nullptr, nullptr, nullptr) != SQLITE_OK)
            {
                logger(ns_log::ERROR) << "DataManager: Failed to insert default user";
                sqlite3_close(_db);
                _db = nullptr;
                return false;
            }

            logger(ns_log::INFO) << "DataManager: Database initialized successfully at " << db_path;
            return true;
        }

        sqlite3* GetDB()
        {
            return _db;
        }

        bool CreateSession(const Session& session);
        Session GetSession(const std::string& session_id);
        std::vector<Session> ListSessions();
        bool DeleteSession(const std::string& session_id);
        bool UpdateSessionTimestamp(const std::string& session_id);

        bool AddMessage(const std::string& session_id, const Message& msg);
        std::vector<Message> GetMessages(const std::string& session_id);

    private:
        sqlite3* _db;
    };

}

#endif
