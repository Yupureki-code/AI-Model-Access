#pragma once
#ifndef CPPHTTPLIB_OPENSSL_SUPPORT
#define CPPHTTPLIB_OPENSSL_SUPPORT
#endif
#include <iostream>
#include <httplib.h>
#include <jsoncpp/json/reader.h>
#include <string>
#include <vector>
#include <jsoncpp/json/json.h>
#include <Logger/logstrategy.h>
#include <unordered_map>
#include <ctime>
#include <random>
#include <iomanip>
#include "config.h"
#include <sstream>

namespace ns_ai_access
{
    /// LLM 调用配置参数
    struct Config
    {
        double temperature = 0.7;  ///< 生成温度，越高越随机
        int max_tokens = 2048;     ///< 单次回复最大 token 数
        Config() = default;
        /// @brief 带参数构造
        /// @param _temperature 生成温度
        /// @param _max_tokens 最大 token 数
        Config(const double& _temperature,const int& _max_tokens)
        {
            temperature = _temperature;
            max_tokens = _max_tokens;
        }
    };

    /// LLM 提供商枚举
    enum LLMProviders
    {
        DEEPSEEK,
        CHATGPT,
        GEMINI,
        OLLAMA
    };

    /// LLM 模型标识信息
    struct LLMModel
    {
        std::string model_name;   ///< 模型名称（如 "deepseek-v4-pro"）
        LLMProviders provider;    ///< 提供商枚举值
        std::string endpoint;     ///< API 服务地址
    };

    /// 聊天消息结构体
    struct Message
    {
        std::string id;        ///< 消息唯一标识（32位十六进制字符串）
        std::string role;      ///< 消息角色（"user"、"assistant"、"system"）
        std::string content;   ///< 消息正文内容
        time_t timestamp;      ///< 消息创建时间戳
        Message() = default;
        /// @brief 构造消息并自动生成 ID 和时间戳
        /// @param _role 消息角色
        /// @param _content 消息内容
        Message(const std::string& _role,const std::string& _content)
        :role(_role),content(_content)
        {
            std::random_device rd;
            std::mt19937 gen(rd());
            std::uniform_int_distribution<> dis(0, 15);
            std::stringstream ss;
            for (int i = 0; i < 32; ++i) {
                ss << std::hex << dis(gen);
            }
            id = ss.str();
            timestamp = std::time(nullptr);
        }
    };

    /// 会话结构体，包含会话元数据与消息列表
    struct Session
    {
        std::string id;            ///< 会话唯一标识
        struct LLMModel model;     ///< 会话关联的 LLM 模型信息
        std::vector<Message> messages; ///< 会话中的消息列表
        time_t created_at;         ///< 会话创建时间戳
        time_t updated_at;        ///< 会话最后更新时间戳
    };

    /// LLM 提供商抽象基类，定义同步/流式消息接口
    class LLMProvider
    {
    public:
        /// 流式回调类型：参数为(内容片段, 是否结束)
        using StreamCallBack = std::function<void(const std::string&,bool)>;

        virtual ~LLMProvider() = default;

        /// @brief 初始化提供商实例
        /// @param model_name 模型名称
        /// @param endpoint API 服务地址
        /// @param config 模型配置参数
        virtual void Init(const std::string& model_name
                         ,const std::string& endpoint
                         ,const Config& config) = 0;

        /// @brief 修改模型配置参数
        /// @param temperature 生成温度
        /// @param max_tokens 最大 token 数
        void ChangeConfig(const double& temperature,const int& max_tokens)
        {
            _config.temperature = temperature;
            _config.max_tokens = max_tokens;
        }

        /// @brief 设置流式回调函数
        /// @param cb 每次 SSE 片段到达时触发的回调
        void SetStreamCallBack(StreamCallBack cb)
        {
            _cb = cb;
        }

        /// @brief 获取当前模型信息
        /// @return 模型标识结构体
        LLMModel GetModel()const
        {
            return _model;
        }

        /// @brief 同步发送消息并等待完整回复
        /// @param messages 对话上下文消息列表
        /// @param reply 输出参数，接收模型完整回复
        /// @return 发送成功返回 true
        virtual bool SendMessage(const std::vector<Message>& messages,std::string* reply) = 0;

        /// @brief 流式发送消息，通过 SSE 逐片段接收回复
        /// @param messages 对话上下文消息列表
        /// @param reply 输出参数，接收完整回复内容（流结束后填充）
        /// @return 发送成功返回 true
        virtual bool SendMessageStream(const std::vector<Message>& messages,std::string* reply) = 0;

    protected:
        LLMModel _model;              ///< 当前模型标识
        Config _config;               ///< 当前模型配置
        bool _is_init = false;        ///< 是否已初始化
        StreamCallBack _cb;           ///< 流式回调函数
    };
};