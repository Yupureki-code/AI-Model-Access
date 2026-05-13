#ifndef SESSION_MANAGER_HPP
#define SESSION_MANAGER_HPP

#include "comm/comm.hpp"
#include <string>
#include <vector>
#include <memory>

namespace ns_ai_access {

class DataManager;

class SessionManager {
public:
    explicit SessionManager(DataManager* dm);

    std::string CreateSession(const std::string& model_name, LLMProviders provider,
                              const std::string& endpoint);
    Session GetSession(const std::string& session_id);
    std::vector<Session> ListSessions();
    bool DeleteSession(const std::string& session_id);
    Message AddMessage(const std::string& session_id, const std::string& role,
                       const std::string& content);
    std::vector<Message> GetMessages(const std::string& session_id);

private:
    DataManager* _dm;
    std::string GenerateUUID();
};

}

#endif
