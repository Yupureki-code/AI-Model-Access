#include "manager/LLMManager.hpp"
#include "providers/DeepSeekProvider.hpp"
#include "providers/OllamaProvider.hpp"

namespace ns_ai_access {

LLMManager::LLMManager() = default;
LLMManager::~LLMManager() = default;

std::unique_ptr<LLMProvider> LLMManager::CreateProvider(LLMProviders provider) {
    switch (provider) {
        case DEEPSEEK:
            return std::make_unique<DeepSeekProvider>();
        case OLLAMA:
            return std::make_unique<OllamaProvider>();
        default:
            return nullptr;
    }
}

std::string LLMManager::SendMessage(const Session& session, const std::string& user_message) {
    auto provider = CreateProvider(session.model.provider);
    if (!provider) {
        return "";
    }

    provider->Init(session.model.model_name, session.model.endpoint, Config());

    auto message_list = BuildMessageList(session, user_message);
    return provider->SendMessage(message_list);
}

std::string LLMManager::SendMessageStream(const Session& session, const std::string& user_message,
                                           std::function<void(const std::string&, bool)> callback) {
    auto provider = CreateProvider(session.model.provider);
    if (!provider) {
        return "";
    }

    provider->Init(session.model.model_name, session.model.endpoint, Config());

    if (callback) {
        provider->SetStreamCallBack(callback);
    }

    auto message_list = BuildMessageList(session, user_message);
    return provider->SendMessageStream(message_list);
}

void LLMManager::SetSystemPrompt(const std::string& prompt) {
    _system_prompt = prompt;
}

std::vector<Message> LLMManager::BuildMessageList(const Session& session, const std::string& user_message) {
    std::vector<Message> result;

    if (!_system_prompt.empty()) {
        result.emplace_back("system", _system_prompt);
    }

    for (const auto& msg : session.messages) {
        result.push_back(msg);
    }

    result.emplace_back("user", user_message);

    return result;
}

}
