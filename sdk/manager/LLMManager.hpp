#pragma once

#include "../comm/comm.hpp"
#include "../providers/DeepSeekProvider.hpp"
#include "../providers/OllamaProvider.hpp"
#include <Logger/logstrategy.h>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace ns_ai_access {

/**
 * @brief 已发现/已注册的模型信息
 */
struct ModelInfo {
    std::string name;       ///< 模型名称（如 "Ollama-llama3.2"）
    LLMProviders provider;  ///< 模型提供商
    std::string endpoint;   ///< 模型接口地址
};

class LLMManager {
private:
    /// @brief 构建发送给 LLM 的消息列表，拼接系统提示词、会话上下文和当前用户消息
    /// @param session 当前会话（含历史消息）
    /// @param user_message 当前用户输入
    /// @return 按顺序排列的消息列表
    std::vector<Message> BuildMessageList(const Session& session, const std::string& user_message) 
    {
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
public:
    LLMManager() = default;
    ~LLMManager() = default;

    /// 禁止拷贝（内部包含 unique_ptr，不可拷贝）
    LLMManager(const LLMManager&) = delete;
    LLMManager& operator=(const LLMManager&) = delete;

    /**
     * @brief 根据提供商类型创建对应的 Provider 实例
     * @param provider 提供商类型枚举
     * @param model_name 模型名称
     * @param endpoint 模型接口地址
     * @param config 模型配置
     * @return 创建成功返回 true，不支持的提供商返回 false
     */
    bool CreateProvider(const LLMProviders& provider
                         ,const std::string& model_name
                         ,const std::string& endpoint
                         ,const Config& config = Config()) 
    {
        std::unique_ptr<LLMProvider> model;
        switch (provider) {
            case DEEPSEEK:
                model = std::make_unique<DeepSeekProvider>();
                break;
            case OLLAMA:
                model = std::make_unique<OllamaProvider>();
                break;
            default:
                return false;
        }
        model->Init(model_name, endpoint, config);
        _models[model_name] = std::move(model);
        logger(ns_log::INFO)<<"成功接入AI API:"<<model_name;
        return true;
    }

    /**
     * @brief 发送同步消息
     * @param model_name 已注册的模型名称
     * @param session 当前会话
     * @param user_message 用户输入内容
     * @param reply 输出参数，接收模型回复
     * @return 发送成功返回 true
     */
    bool SendMessage(const std::string& model_name,const Session& session, const std::string& user_message,std::string* reply) 
    {
        auto provider = _models.find(model_name);
        if (provider == _models.end()) 
        {
            logger(ns_log::ERROR)<<"未找到该model:"<<model_name;
            return false;
        }

        auto message_list = BuildMessageList(session, user_message);
        return provider->second->SendMessage(message_list,reply);
    }

    /**
     * @brief 发送流式消息
     * @param model_name 已注册的模型名称
     * @param session 当前会话
     * @param user_message 用户输入内容
     * @param reply 输出参数，接收完整回复内容
     * @param cb 流式回调函数，每收到一个片段调用；可为 nullptr
     * @return 发送成功返回 true
     */
    bool SendMessageStream(const std::string& model_name,const Session& session, const std::string& user_message,std::string* reply, LLMProvider::StreamCallBack cb = nullptr) 
    {
        auto provider = _models.find(model_name);
        if (provider == _models.end()) 
        {
            logger(ns_log::ERROR)<<"未找到该model:"<<model_name;
            return false;
        }

        if (cb) {
            provider->second->SetStreamCallBack(cb);
        }

        auto message_list = BuildMessageList(session, user_message);
        return provider->second->SendMessageStream(message_list,reply);
    }

    /**
     * @brief 设置系统提示词
     * @param prompt 系统提示词内容
     */
    void SetSystemPrompt(const std::string& prompt) {
        _system_prompt = prompt;
    }

    /**
     * @brief 返回所有已注册模型的列表
     * @return 模型映射的常引用
     */
    const std::unordered_map<std::string,std::unique_ptr<LLMProvider>>& ListModels() const 
    {
        return _models;
    }

    /**
     * @brief 从 Ollama 服务自动发现可用模型并注册
     * @param endpoint Ollama 服务地址（如 http://localhost:11434）
     * @return 成功注册的模型数量
     */
    int DiscoverOllamaModels(const std::string& endpoint)
    {
        httplib::Client client(endpoint);
        client.set_connection_timeout(5, 0);
        client.set_read_timeout(10, 0);

        auto res = client.Get("/api/tags");
        if (!res || res->status != 200) {
            logger(ns_log::ERROR) << "DiscoverOllamaModels: 无法连接 Ollama 服务: " << endpoint;
            return 0;
        }

        Json::Reader reader;
        Json::Value root;
        if (!reader.parse(res->body, root) || !root.isMember("models")) {
            logger(ns_log::ERROR) << "DiscoverOllamaModels: 解析 Ollama 响应失败";
            return 0;
        }

        int count = 0;
        const Json::Value& models = root["models"];
        for (const auto& m : models) {
            std::string name = m.get("name", "").asString();
            if (name.empty()) continue;
            if (CreateProvider(OLLAMA, name, endpoint)) {
                ++count;
            }
        }

        logger(ns_log::INFO) << "DiscoverOllamaModels: 从 " << endpoint << " 注册了 " << count << " 个模型";
        return count;
    }

private:
    std::string _system_prompt;
    std::unordered_map<std::string,std::unique_ptr<LLMProvider>> _models;
};

} // namespace ns_ai_access