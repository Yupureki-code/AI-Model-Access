#include "manager/DataManager.hpp"
#include "comm/comm.hpp"
#include <random>
#include <sstream>
#include <iomanip>
#include <vector>
#include <ctime>

namespace ns_ai_access
{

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

static LLMProviders ProviderStringToEnum(const std::string& s)
{
    if (s == "deepseek") return DEEPSEEK;
    if (s == "ollama")   return OLLAMA;
    if (s == "chatgpt")  return CHATGPT;
    if (s == "gemini")   return GEMINI;
    return DEEPSEEK;
}

bool DataManager::CreateSession(const Session& session)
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

Session DataManager::GetSession(const std::string& session_id)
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

std::vector<Session> DataManager::ListSessions()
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

bool DataManager::DeleteSession(const std::string& session_id)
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

bool DataManager::AddMessage(const std::string& session_id, const Message& msg)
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

std::vector<Message> DataManager::GetMessages(const std::string& session_id)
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

bool DataManager::UpdateSessionTimestamp(const std::string& session_id)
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

}
