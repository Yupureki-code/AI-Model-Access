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
    class DeepSeekProvider : public LLMProvider
    {
    public:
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
        std::string SendMessage(const std::vector<Message>& messages)override
        {
            if(!_is_init) {
                logger(ns_log::ERROR)<<"provider未初始化!";
                return "";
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
                return "";
            }
            Json::Reader reader;
            Json::Value injson;
            reader.parse(response->body,injson);
            std::string in = injson["choices"][0]["message"]["content"].asString();
            if(in.empty())
                logger(ns_log::ERROR)<<"json解析失败,没有正文!";
            return in;
        }
        std::string SendMessageStream(const std::vector<Message>& messages)override
        {
            std::string result = SendMessage(messages);
            if (_cb) {
                _cb(result, false);
                _cb("", true);
            }
            return result;
        }
    private:
        std::string _api_key;
    };
};