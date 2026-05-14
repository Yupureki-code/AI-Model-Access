#ifndef SESSION_MANAGER_HPP
#define SESSION_MANAGER_HPP

#include "comm/comm.hpp"
#include "manager/DataManager.hpp"
#include <string>
#include <vector>
#include <memory>
#include <random>
#include <sstream>
#include <iomanip>
#include <ctime>

namespace ns_ai_access {

class SessionManager {
public:
    explicit SessionManager(DataManager* dm)
        : _dm(dm)
    {
    }

    std::string CreateSession(const std::string& model_name, LLMProviders provider,
                               const std::string& endpoint)
    {
        Session session;
        session.id = GenerateUUID();
        session.model.model_name = model_name;
        session.model.provider = provider;
        session.model.endpoint = endpoint;
        session.created_at = std::time(nullptr);
        session.updated_at = session.created_at;

        _dm->CreateSession(session);
        return session.id;
    }

    Session GetSession(const std::string& session_id)
    {
        return _dm->GetSession(session_id);
    }

    std::vector<Session> ListSessions()
    {
        return _dm->ListSessions();
    }

    bool DeleteSession(const std::string& session_id)
    {
        return _dm->DeleteSession(session_id);
    }

    Message AddMessage(const std::string& session_id, const std::string& role,
                        const std::string& content)
    {
        Message msg(role, content);
        _dm->AddMessage(session_id, msg);
        _dm->UpdateSessionTimestamp(session_id);
        return msg;
    }

    std::vector<Message> GetMessages(const std::string& session_id)
    {
        return _dm->GetMessages(session_id);
    }

private:
    DataManager* _dm;
    std::string GenerateUUID()
    {
        std::random_device rd;
        std::mt19937 gen(rd());
        std::uniform_int_distribution<> dis(0, 15);
        std::stringstream ss;
        for (int i = 0; i < 32; ++i) {
            ss << std::hex << dis(gen);
        }
        return ss.str();
    }
};

}

#endif
