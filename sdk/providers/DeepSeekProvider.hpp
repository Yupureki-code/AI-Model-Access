#pragma once
#include "../comm/comm.hpp"
#include <Logger/logstrategy.h>
#include <cmath>
#include <cstdlib>
#include <httplib.h>
#include <jsoncpp/json/reader.h>
#include <jsoncpp/json/value.h>
#include <jsoncpp/json/writer.h>

namespace ns_ai_access
{
    /// DeepSeek LLM 提供商实现，支持同步与流式（SSE）对话接口
    class DeepSeekProvider : public LLMProvider
    {
    public:
        /// @brief 初始化 DeepSeek 提供商
        /// @param model_name 模型名称（如 "deepseek-v4-pro"）
        /// @param endpoint API 地址（如 "https://api.deepseek.com"）
        /// @param config 生成配置参数
        void Init(const std::string& model_name,const std::string& endpoint,const Config& config)override
        {
            _model.provider = DEEPSEEK;
            _model.model_name = model_name;
            _model.endpoint = endpoint;
            _config = config;
            const char* key = getenv("DEEPSEEK_API_KEY");
            _api_key = key ? key : "";
            _is_init = true;
        }

        /// @brief 同步发送消息，等待完整回复
        /// @param messages 对话上下文消息列表
        /// @param reply 输出参数，接收模型完整回复
        /// @return 请求成功且解析到有效内容时返回 true
        bool SendMessage(const std::vector<Message>& messages,std::string* reply)override
        {
            if(!_is_init) {
                logger(ns_log::ERROR)<<"provider未初始化!";
                return false;
            }
            Json::Value array(Json::arrayValue);
            for(auto & it : messages)
            {
                Json::Value msg;
                msg["role"] = it.role;
                msg["content"] = it.content;
                array.append(msg);
            }
            Json::Value message;
            message["messages"] = array;
            message["model"] = _model.model_name;
            message["temperature"] = _config.temperature;
            message["max_tokens"] = _config.max_tokens;
            Json::FastWriter writer;
            std::string request = writer.write(message);
            httplib::Client client(_model.endpoint);
            client.set_connection_timeout(30,0);
            client.set_read_timeout(60,0);
            httplib::Headers headers = {
                {"Authorization", "Bearer " + _api_key},
                {"Content-Type", "application/json"}
            };
            auto response = client.Post("/v1/chat/completions",headers,request,"application/json");
            if(!response || response->status != 200) {
                logger(ns_log::ERROR)<<"client Post失败!";
                return false;
            }
            Json::Reader reader;
            Json::Value injson;
            reader.parse(response->body,injson);
            std::string in = injson["choices"][0]["message"]["content"].asString();
            if(in.empty())
            {
                logger(ns_log::ERROR)<<"json解析失败,没有正文!";
                return false;
            }
            *reply = in;
            return true;
        }

        /// @brief 流式发送消息，通过 SSE 逐 token 接收回复
        /// @param messages 对话上下文消息列表
        /// @param reply 输出参数，流结束后填充完整回复
        /// @return 连接成功且回复接收完成时返回 true
        ///
        /// DeepSeek 流式接口与 OpenAI 兼容：
        /// - POST /v1/chat/completions，body 中加 "stream": true
        /// - 响应格式为 SSE，每行 data: {json}，其中 json.choices[0].delta.content 为内容片段
        /// - 流结尾发送 data: [DONE]
        ///
        /// 内部使用 httplib::Request::content_receiver 逐块接收数据，
        /// 按 "\n\n" 分割 SSE 事件后解析 data: 前缀，
        /// 提取 delta.content 片段并通过 _cb 回调逐片段上报。
        bool SendMessageStream(const std::vector<Message>& messages,std::string* reply)override
        {
            if(!_is_init) {
                logger(ns_log::ERROR)<<"provider未初始化!";
                return false;
            }

            Json::Value array(Json::arrayValue);
            for(const auto& it : messages)
            {
                Json::Value msg;
                msg["role"] = it.role;
                msg["content"] = it.content;
                array.append(msg);
            }

            Json::Value root;
            root["messages"] = array;
            root["model"] = _model.model_name;
            root["temperature"] = _config.temperature;
            root["max_tokens"] = _config.max_tokens;
            root["stream"] = true;

            Json::FastWriter writer;
            std::string body_str = writer.write(root);

            httplib::Client client(_model.endpoint);
            client.set_connection_timeout(30,0);
            client.set_read_timeout(300,0);

            httplib::Headers headers = {
                {"Authorization", "Bearer " + _api_key},
                {"Content-Type", "application/json"}
            };

            std::string buffer;
            bool has_error = false;
            std::string result;

            httplib::Request req;
            req.method = "POST";
            req.path = "/v1/chat/completions";
            req.headers = headers;
            req.body = body_str;

            req.content_receiver = [&](const char* data,size_t data_length,uint64_t,uint64_t)->bool
            {
                buffer.append(data,data_length);

                size_t pos = 0;
                while((pos = buffer.find("\n\n")) != std::string::npos)
                {
                    std::string event = buffer.substr(0,pos);
                    buffer.erase(0,pos + 2);

                    std::istringstream event_stream(event);
                    std::string line;
                    while(std::getline(event_stream,line))
                    {
                        if(line.find("data: ") == 0)
                        {
                            std::string payload = line.substr(6);

                            if(payload == "[DONE]")
                            {
                                _cb("",true);
                                return true;
                            }

                            Json::Reader reader;
                            Json::Value chunk;
                            if(reader.parse(payload,chunk))
                            {
                                const Json::Value& delta = chunk["choices"][0]["delta"];
                                if(delta.isMember("content"))
                                {
                                    std::string content = delta["content"].asString();
                                    if(!content.empty())
                                    {
                                        result += content;
                                        _cb(content,false);
                                    }
                                }
                            }
                        }
                    }
                }
                return true;
            };

            req.response_handler = [&](const httplib::Response& resp)->bool
            {
                if(resp.status != 200)
                {
                    has_error = true;
                    logger(ns_log::ERROR)<<"DeepSeek 流式请求失败! status="<<resp.status;
                    return false;
                }
                return true;
            };

            auto res = client.send(req);
            if(!res || has_error)
            {
                if(!has_error)
                {
                    logger(ns_log::ERROR)<<"DeepSeek 流式连接失败!";
                }
                return false;
            }
            *reply = result;
            return true;
        }
    private:
        std::string _api_key;  ///< DeepSeek API 密钥，从环境变量 DEEPSEEK_API_KEY 读取
    };
};