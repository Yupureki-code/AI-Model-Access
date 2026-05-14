#ifndef DATA_MANAGER_HPP
#define DATA_MANAGER_HPP

#include <string>
#include <vector>
#include <sqlite3.h>
#include <Logger/logstrategy.h>
#include "../comm/comm.hpp"
#include <ctime>
#include <random>
#include <sstream>
#include <iomanip>
#include <sys/stat.h>
#include <cstdio>

namespace ns_ai_access
{

namespace {

/// @brief 将 LLM 提供商枚举转为字符串
/// @param p 提供商枚举值
/// @return 对应的小写字符串标识
static std::string ProviderEnumToString(LLMProviders p)
{
    switch (p)
    {
    case DEEPSEEK: return "deepseek";
    case OLLAMA:   return "ollama";
    case CHATGPT:  return "chatgpt";
    case GEMINI:   return "gemini";
    default:       return "unknown";
    }
}

/// @brief 将字符串反向解析为 LLM 提供商枚举
/// @param s 提供商字符串标识（不区分大小写）
/// @return 对应的枚举值，未匹配时默认返回 DEEPSEEK
static LLMProviders ProviderStringToEnum(const std::string& s)
{
    if (s == "deepseek") return DEEPSEEK;
    if (s == "ollama")   return OLLAMA;
    if (s == "chatgpt")  return CHATGPT;
    if (s == "gemini")   return GEMINI;
    return DEEPSEEK;
}

}

    /// SQLite 数据持久化管理器，负责会话、消息和用户的 CRUD 操作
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

        /// @brief 初始化数据库连接并建表
        /// @param db_path 数据库文件路径（如 "./data/ai_access.db"）
        /// @return 初始化成功返回 true
        ///
        /// 初始化流程：
        /// 1. 清理可能残留的 WAL/SHM 文件，避免与新建数据库产生不一致
        /// 2. 打开数据库文件（不存在则自动创建）
        /// 3. 设置 WAL 模式和外键约束
        /// 4. 创建 users、sessions、messages 三张表（IF NOT EXISTS）
        /// 5. 插入默认用户 default_user
        bool Initialize(const std::string& db_path)
        {
            {
                std::string wal_path = db_path + "-wal";
                std::string shm_path = db_path + "-shm";
                struct stat st;
                if (stat(db_path.c_str(), &st) != 0)
                {
                    /// 主数据库文件不存在，删除可能残留的 WAL/SHM 文件
                    std::remove(wal_path.c_str());
                    std::remove(shm_path.c_str());
                }
                else
                {
                    bool need_cleanup = false;
                    sqlite3* test_db = nullptr;
                    int rc = sqlite3_open_v2(db_path.c_str(), &test_db,
                        SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, nullptr);
                    if (rc == SQLITE_OK)
                    {
                        char* err_msg = nullptr;
                        rc = sqlite3_exec(test_db, "SELECT 1 FROM sqlite_master LIMIT 1;",
                            nullptr, nullptr, &err_msg);
                        if (rc != SQLITE_OK)
                        {
                            /// 数据库损坏，需要删除全部文件重建
                            need_cleanup = true;
                            if (err_msg) sqlite3_free(err_msg);
                        }
                        sqlite3_close(test_db);
                    }
                    else
                    {
                        need_cleanup = true;
                        if (test_db) sqlite3_close(test_db);
                    }
                    if (need_cleanup)
                    {
                        std::remove(db_path.c_str());
                        std::remove(wal_path.c_str());
                        std::remove(shm_path.c_str());
                    }
                }
            }

            if (sqlite3_open(db_path.c_str(), &_db) != SQLITE_OK)
            {
                logger(ns_log::ERROR) << "DataManager: 打开数据库失败: " << db_path;
                _db = nullptr;
                return false;
            }

            /// 确保数据库文件所在目录存在（sqlite3_open 不会自动创建目录）
            {
                std::string dir_path;
                size_t pos = db_path.find_last_of('/');
                if (pos != std::string::npos)
                {
                    dir_path = db_path.substr(0, pos);
                }
                struct stat st;
                if (!dir_path.empty() && stat(dir_path.c_str(), &st) != 0)
                {
                    std::string cmd = "mkdir -p " + dir_path;
                    std::system(cmd.c_str());
                }
            }

            const char* pragma_wal = "PRAGMA journal_mode=WAL;";
            if (sqlite3_exec(_db, pragma_wal, nullptr, nullptr, nullptr) != SQLITE_OK)
            {
                logger(ns_log::ERROR) << "DataManager: 设置WAL MODE失败";
                sqlite3_close(_db);
                _db = nullptr;
                return false;
            }

            const char* pragma_fk = "PRAGMA foreign_keys=ON;";
            if (sqlite3_exec(_db, pragma_fk, nullptr, nullptr, nullptr) != SQLITE_OK)
            {
                logger(ns_log::ERROR) << "DataManager: 启用外键失败";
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
                logger(ns_log::ERROR) << "DataManager: 创建user表失败: " << sqlite3_errmsg(_db);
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
                logger(ns_log::ERROR) << "DataManager: 创建sessions表失败: " << sqlite3_errmsg(_db);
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
                logger(ns_log::ERROR) << "DataManager: 创建messages表失败: " << sqlite3_errmsg(_db);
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
                logger(ns_log::ERROR) << "DataManager: 插入默认用户失败: " << sqlite3_errmsg(_db);
                sqlite3_close(_db);
                _db = nullptr;
                return false;
            }

            logger(ns_log::INFO) << "DataManager: 数据库初始化成功: " << db_path;
            return true;
        }

        /// @brief 获取底层 SQLite 数据库句柄
        /// @return SQLite 数据库指针，可能为 nullptr
        sqlite3* GetDB()
        {
            return _db;
        }

        /// @brief 创建新会话并持久化到数据库
        /// @param session 包含会话信息的结构体
        /// @return 插入成功返回 true
        bool CreateSession(const Session& session)
        {
            if (!_db)
            {
                logger(ns_log::ERROR) << "DataManager::CreateSession: database not initialized";
                return false;
            }

            const char* sql = "INSERT INTO sessions (id, user_id, model_name, provider, created_at, updated_at) "
                              "VALUES (?, 'default_user', ?, ?, ?, ?)";
            sqlite3_stmt* stmt = nullptr;
            int rc = sqlite3_prepare_v2(_db, sql, -1, &stmt, nullptr);
            if (rc != SQLITE_OK)
            {
                logger(ns_log::ERROR) << "DataManager::CreateSession: prepare failed: " << sqlite3_errmsg(_db);
                return false;
            }

            std::string provider_str = ProviderEnumToString(session.model.provider);

            sqlite3_bind_text(stmt, 1, session.id.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(stmt, 2, session.model.model_name.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(stmt, 3, provider_str.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_int64(stmt, 4, static_cast<sqlite3_int64>(session.created_at));
            sqlite3_bind_int64(stmt, 5, static_cast<sqlite3_int64>(session.updated_at));

            rc = sqlite3_step(stmt);
            sqlite3_finalize(stmt);

            if (rc != SQLITE_DONE)
            {
                logger(ns_log::ERROR) << "DataManager::CreateSession: step failed: " << sqlite3_errmsg(_db);
                return false;
            }

            return true;
        }

        /// @brief 获取指定会话及其所有消息
        /// @param session_id 会话唯一标识
        /// @return 会话结构体，未找到时 id 为空字符串
        Session GetSession(const std::string& session_id)
        {
            Session session;
            session.id = "";

            if (!_db)
            {
                logger(ns_log::ERROR) << "DataManager::GetSession: database not initialized";
                return session;
            }

            {
                const char* sql = "SELECT id, model_name, provider, created_at, updated_at FROM sessions WHERE id = ?";
                sqlite3_stmt* stmt = nullptr;
                int rc = sqlite3_prepare_v2(_db, sql, -1, &stmt, nullptr);
                if (rc != SQLITE_OK)
                {
                    logger(ns_log::ERROR) << "DataManager::GetSession: prepare sessions failed: " << sqlite3_errmsg(_db);
                    return session;
                }

                sqlite3_bind_text(stmt, 1, session_id.c_str(), -1, SQLITE_TRANSIENT);

                rc = sqlite3_step(stmt);
                if (rc == SQLITE_ROW)
                {
                    session.id = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
                    session.model.model_name = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
                    session.model.provider = ProviderStringToEnum(
                        reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2)));
                    session.created_at = static_cast<time_t>(sqlite3_column_int64(stmt, 3));
                    session.updated_at = static_cast<time_t>(sqlite3_column_int64(stmt, 4));
                }

                sqlite3_finalize(stmt);

                if (session.id.empty())
                    return session;
            }

            {
                const char* sql = "SELECT id, role, content, timestamp FROM messages WHERE session_id = ? ORDER BY timestamp ASC";
                sqlite3_stmt* stmt = nullptr;
                int rc = sqlite3_prepare_v2(_db, sql, -1, &stmt, nullptr);
                if (rc != SQLITE_OK)
                {
                    logger(ns_log::ERROR) << "DataManager::GetSession: prepare messages failed: " << sqlite3_errmsg(_db);
                    return session;
                }

                sqlite3_bind_text(stmt, 1, session_id.c_str(), -1, SQLITE_TRANSIENT);

                while ((rc = sqlite3_step(stmt)) == SQLITE_ROW)
                {
                    Message msg;
                    msg.id = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
                    msg.role = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
                    msg.content = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
                    msg.timestamp = static_cast<time_t>(sqlite3_column_int64(stmt, 3));
                    session.messages.push_back(std::move(msg));
                }

                sqlite3_finalize(stmt);
            }

            return session;
        }

        /// @brief 列出所有会话，按更新时间降序排列
        /// @return 会话列表
        std::vector<Session> ListSessions()
        {
            std::vector<Session> sessions;

            if (!_db)
            {
                logger(ns_log::ERROR) << "DataManager::ListSessions: database not initialized";
                return sessions;
            }

            const char* sql = "SELECT id, model_name, provider, created_at, updated_at FROM sessions ORDER BY updated_at DESC";
            sqlite3_stmt* stmt = nullptr;
            int rc = sqlite3_prepare_v2(_db, sql, -1, &stmt, nullptr);
            if (rc != SQLITE_OK)
            {
                logger(ns_log::ERROR) << "DataManager::ListSessions: prepare failed: " << sqlite3_errmsg(_db);
                return sessions;
            }

            while ((rc = sqlite3_step(stmt)) == SQLITE_ROW)
            {
                Session session;
                session.id = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
                session.model.model_name = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
                session.model.provider = ProviderStringToEnum(
                    reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2)));
                session.created_at = static_cast<time_t>(sqlite3_column_int64(stmt, 3));
                session.updated_at = static_cast<time_t>(sqlite3_column_int64(stmt, 4));
                sessions.push_back(std::move(session));
            }

            sqlite3_finalize(stmt);

            return sessions;
        }

        /// @brief 删除指定会话及其所有消息（外键级联）
        /// @param session_id 会话唯一标识
        /// @return 删除成功且会话存在时返回 true
        bool DeleteSession(const std::string& session_id)
        {
            if (!_db)
            {
                logger(ns_log::ERROR) << "DataManager::DeleteSession: database not initialized";
                return false;
            }

            {
                const char* sql = "DELETE FROM messages WHERE session_id = ?";
                sqlite3_stmt* stmt = nullptr;
                int rc = sqlite3_prepare_v2(_db, sql, -1, &stmt, nullptr);
                if (rc != SQLITE_OK)
                {
                    logger(ns_log::ERROR) << "DataManager::DeleteSession: prepare messages delete failed: " << sqlite3_errmsg(_db);
                    return false;
                }

                sqlite3_bind_text(stmt, 1, session_id.c_str(), -1, SQLITE_TRANSIENT);
                rc = sqlite3_step(stmt);
                sqlite3_finalize(stmt);

                if (rc != SQLITE_DONE)
                {
                    logger(ns_log::ERROR) << "DataManager::DeleteSession: messages delete step failed: " << sqlite3_errmsg(_db);
                    return false;
                }
            }

            {
                const char* sql = "DELETE FROM sessions WHERE id = ?";
                sqlite3_stmt* stmt = nullptr;
                int rc = sqlite3_prepare_v2(_db, sql, -1, &stmt, nullptr);
                if (rc != SQLITE_OK)
                {
                    logger(ns_log::ERROR) << "DataManager::DeleteSession: prepare session delete failed: " << sqlite3_errmsg(_db);
                    return false;
                }

                sqlite3_bind_text(stmt, 1, session_id.c_str(), -1, SQLITE_TRANSIENT);
                rc = sqlite3_step(stmt);
                int changes = sqlite3_changes(_db);
                sqlite3_finalize(stmt);

                if (rc != SQLITE_DONE)
                {
                    logger(ns_log::ERROR) << "DataManager::DeleteSession: session delete step failed: " << sqlite3_errmsg(_db);
                    return false;
                }

                return changes > 0;
            }
        }

        /// @brief 向指定会话添加一条消息
        /// @param session_id 会话唯一标识
        /// @param msg 消息结构体（含自动生成的 ID 和时间戳）
        /// @return 插入成功返回 true
        bool AddMessage(const std::string& session_id, const Message& msg)
        {
            if (!_db)
            {
                logger(ns_log::ERROR) << "DataManager::AddMessage: database not initialized";
                return false;
            }

            const char* sql = "INSERT INTO messages (id, session_id, role, content, timestamp) VALUES (?, ?, ?, ?, ?)";
            sqlite3_stmt* stmt = nullptr;
            int rc = sqlite3_prepare_v2(_db, sql, -1, &stmt, nullptr);
            if (rc != SQLITE_OK)
            {
                logger(ns_log::ERROR) << "DataManager::AddMessage: prepare failed: " << sqlite3_errmsg(_db);
                return false;
            }

            sqlite3_bind_text(stmt, 1, msg.id.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(stmt, 2, session_id.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(stmt, 3, msg.role.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(stmt, 4, msg.content.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_int64(stmt, 5, static_cast<sqlite3_int64>(msg.timestamp));

            rc = sqlite3_step(stmt);
            sqlite3_finalize(stmt);

            if (rc != SQLITE_DONE)
            {
                logger(ns_log::ERROR) << "DataManager::AddMessage: step failed: " << sqlite3_errmsg(_db);
                return false;
            }

            return true;
        }

        /// @brief 获取指定会话的所有消息，按时间升序排列
        /// @param session_id 会话唯一标识
        /// @return 消息列表
        std::vector<Message> GetMessages(const std::string& session_id)
        {
            std::vector<Message> messages;

            if (!_db)
            {
                logger(ns_log::ERROR) << "DataManager::GetMessages: database not initialized";
                return messages;
            }

            const char* sql = "SELECT id, role, content, timestamp FROM messages WHERE session_id = ? ORDER BY timestamp ASC";
            sqlite3_stmt* stmt = nullptr;
            int rc = sqlite3_prepare_v2(_db, sql, -1, &stmt, nullptr);
            if (rc != SQLITE_OK)
            {
                logger(ns_log::ERROR) << "DataManager::GetMessages: prepare failed: " << sqlite3_errmsg(_db);
                return messages;
            }

            sqlite3_bind_text(stmt, 1, session_id.c_str(), -1, SQLITE_TRANSIENT);

            while ((rc = sqlite3_step(stmt)) == SQLITE_ROW)
            {
                Message msg;
                msg.id = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
                msg.role = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
                msg.content = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
                msg.timestamp = static_cast<time_t>(sqlite3_column_int64(stmt, 3));
                messages.push_back(std::move(msg));
            }

            sqlite3_finalize(stmt);

            return messages;
        }

        /// @brief 更新会话的 updated_at 时间戳为当前时间
        /// @param session_id 会话唯一标识
        /// @return 更新成功返回 true
        bool UpdateSessionTimestamp(const std::string& session_id)
        {
            if (!_db)
            {
                logger(ns_log::ERROR) << "DataManager::UpdateSessionTimestamp: database not initialized";
                return false;
            }

            const char* sql = "UPDATE sessions SET updated_at = ? WHERE id = ?";
            sqlite3_stmt* stmt = nullptr;
            int rc = sqlite3_prepare_v2(_db, sql, -1, &stmt, nullptr);
            if (rc != SQLITE_OK)
            {
                logger(ns_log::ERROR) << "DataManager::UpdateSessionTimestamp: prepare failed: " << sqlite3_errmsg(_db);
                return false;
            }

            sqlite3_bind_int64(stmt, 1, static_cast<sqlite3_int64>(std::time(nullptr)));
            sqlite3_bind_text(stmt, 2, session_id.c_str(), -1, SQLITE_TRANSIENT);

            rc = sqlite3_step(stmt);
            sqlite3_finalize(stmt);

            if (rc != SQLITE_DONE)
            {
                logger(ns_log::ERROR) << "DataManager::UpdateSessionTimestamp: step failed: " << sqlite3_errmsg(_db);
                return false;
            }

            return true;
        }

        /// @brief 删除指定会话中最后一条 assistant 消息
        /// @param session_id 会话唯一标识
        /// @return 删除成功返回 true，无 assistant 消息时返回 false
        bool DeleteLastAssistantMessage(const std::string& session_id)
        {
            if (!_db)
            {
                logger(ns_log::ERROR) << "DataManager::DeleteLastAssistantMessage: database not initialized";
                return false;
            }

            const char* sql = "SELECT id FROM messages WHERE session_id = ? AND role = 'assistant' ORDER BY timestamp DESC LIMIT 1";
            sqlite3_stmt* stmt = nullptr;
            int rc = sqlite3_prepare_v2(_db, sql, -1, &stmt, nullptr);
            if (rc != SQLITE_OK)
            {
                logger(ns_log::ERROR) << "DataManager::DeleteLastAssistantMessage: select prepare failed: " << sqlite3_errmsg(_db);
                return false;
            }

            sqlite3_bind_text(stmt, 1, session_id.c_str(), -1, SQLITE_TRANSIENT);

            std::string last_msg_id;
            rc = sqlite3_step(stmt);
            if (rc == SQLITE_ROW)
            {
                last_msg_id = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
            }
            sqlite3_finalize(stmt);

            if (last_msg_id.empty())
            {
                logger(ns_log::ERROR) << "DataManager::DeleteLastAssistantMessage: no assistant message found";
                return false;
            }

            const char* del_sql = "DELETE FROM messages WHERE id = ?";
            sqlite3_stmt* del_stmt = nullptr;
            rc = sqlite3_prepare_v2(_db, del_sql, -1, &del_stmt, nullptr);
            if (rc != SQLITE_OK)
            {
                logger(ns_log::ERROR) << "DataManager::DeleteLastAssistantMessage: delete prepare failed: " << sqlite3_errmsg(_db);
                return false;
            }

            sqlite3_bind_text(del_stmt, 1, last_msg_id.c_str(), -1, SQLITE_TRANSIENT);
            rc = sqlite3_step(del_stmt);
            sqlite3_finalize(del_stmt);

            if (rc != SQLITE_DONE)
            {
                logger(ns_log::ERROR) << "DataManager::DeleteLastAssistantMessage: delete step failed: " << sqlite3_errmsg(_db);
                return false;
            }

            return true;
        }

    private:
        sqlite3* _db;  ///< SQLite 数据库句柄
    };

}

#endif