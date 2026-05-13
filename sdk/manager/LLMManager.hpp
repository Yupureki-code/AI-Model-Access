#ifndef LLM_MANAGER_HPP
#define LLM_MANAGER_HPP

#include "comm/comm.hpp"
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace ns_ai_access {

class LLMManager {
public:
    LLMManager();
    ~LLMManager();

    std::unique_ptr<LLMProvider> CreateProvider(LLMProviders provider);

    std::string SendMessage(const Session& session, const std::string& user_message);

    std::string SendMessageStream(const Session& session, const std::string& user_message,
                                   std::function<void(const std::string&, bool)> callback);

    void SetSystemPrompt(const std::string& prompt);

private:
    std::string _system_prompt;
    std::vector<Message> BuildMessageList(const Session& session, const std::string& user_message);
};

} // namespace ns_ai_access
#endif
