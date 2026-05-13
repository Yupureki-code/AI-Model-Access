#ifndef CHAT_SERVER_HPP
#define CHAT_SERVER_HPP

#include <string>
#include <memory>
#include <httplib.h>

#include "comm/comm.hpp"

namespace ns_ai_access {
class SessionManager;
class LLMManager;
}

class ChatServer {
public:
    ChatServer(ns_ai_access::SessionManager* sm, ns_ai_access::LLMManager* lm);
    bool Start(int port);
    void Stop();

private:
    void SetupRoutes(httplib::Server& svr);

    ns_ai_access::SessionManager* _sm;
    ns_ai_access::LLMManager* _lm;
    std::unique_ptr<httplib::Server> _svr;

    // JSON serialization helpers
    std::string SessionToJson(const ns_ai_access::Session& s);
    std::string MessageToJson(const ns_ai_access::Message& m);
    std::string SessionsToJson(const std::vector<ns_ai_access::Session>& sessions);
    std::string MessagesToJson(const std::vector<ns_ai_access::Message>& msgs);
    std::string ErrorJson(const std::string& msg, int code);
    ns_ai_access::LLMProviders ParseProvider(const std::string& str);
};

#endif
