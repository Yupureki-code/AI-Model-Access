#ifndef SESSION_MANAGER_HPP
#define SESSION_MANAGER_HPP

#include "../comm/comm.hpp"
#include "DataManager.hpp"
#include "DataManager.hpp"
#include <string>
#include <vector>
#include <memory>
#include <random>
#include <sstream>
#include <iomanip>
#include <ctime>

namespace ns_ai_access {

/// 会话管理器，封装业务逻辑层，对外提供会话与消息的 CRUD 操作
class SessionManager {
private:
    /// @brief 生成 32 位随机十六进制 UUID
    /// @return UUID 字符串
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
public:
    /// @brief 构造会话管理器
    /// @param dm 数据持久化管理器共享指针
    explicit SessionManager(std::shared_ptr<DataManager> dm)
        : _dm(dm)
    {
    }

    /// @brief 创建新会话
    /// @param model_name 模型名称
    /// @param provider 提供商枚举值
    /// @param endpoint API 服务地址
    /// @return 新创建的会话 ID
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

    /// @brief 获取指定会话及其消息列表
    /// @param session_id 会话唯一标识
    /// @return 会话结构体
    Session GetSession(const std::string& session_id)
    {
        return _dm->GetSession(session_id);
    }

    /// @brief 列出所有会话
    /// @return 会话列表
    std::vector<Session> ListSessions()
    {
        return _dm->ListSessions();
    }

    /// @brief 删除指定会话及其消息
    /// @param session_id 会话唯一标识
    /// @return 删除成功返回 true
    bool DeleteSession(const std::string& session_id)
    {
        return _dm->DeleteSession(session_id);
    }

    /// @brief 向指定会话添加消息并更新会话时间戳
    /// @param session_id 会话唯一标识
    /// @param role 消息角色（"user"、"assistant"、"system"）
    /// @param content 消息内容
    /// @return 新创建的消息结构体
    Message AddMessage(const std::string& session_id, const std::string& role,
                        const std::string& content)
    {
        Message msg(role, content);
        _dm->AddMessage(session_id, msg);
        _dm->UpdateSessionTimestamp(session_id);
        return msg;
    }

    /// @brief 获取指定会话的所有消息
    /// @param session_id 会话唯一标识
    /// @return 消息列表
    std::vector<Message> GetMessages(const std::string& session_id)
    {
        return _dm->GetMessages(session_id);
    }

    /// @brief 删除指定会话中最后一条 assistant 消息
    /// @param session_id 会话唯一标识
    /// @return 删除成功返回 true，无 assistant 消息时返回 false
    bool DeleteLastAssistantMessage(const std::string& session_id)
    {
        return _dm->DeleteLastAssistantMessage(session_id);
    }

private:
    std::shared_ptr<DataManager> _dm;  ///< 数据持久化管理器
};

}

#endif