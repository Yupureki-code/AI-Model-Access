#pragma once
#include "../comm/comm.hpp"
#include <functional>
#include <httplib.h>
#include <jsoncpp/json/reader.h>
#include <jsoncpp/json/value.h>
#include <jsoncpp/json/writer.h>

namespace ns_ai_access
{
    class OllamaProvider : public LLMProvider
    {
    public:
        void Init(const std::string& model_name,const std::string& endpoint,const Config& config)override
        {
            _model.provider = OLLAMA;
            _model.model_name = model_name;
            _model.endpoint = endpoint;
            _config = config;
            _is_init = true;
        }
        std::string SendMessage(const std::vector<Message>& messages)override
        {
            if(!_is_init)
            {
                logger(ns_log::ERROR)<<"provider未初始化!";
                return "";
            }
            Json::Value out_json;
            Json::Value array(Json::arrayValue);
            for(auto & it : messages)
            {
                Json::Value msg;
                msg["role"] = it.role;
                msg["content"] = it.content;
                array.append(msg);
            }
            out_json["model"] = _model.model_name;
            out_json["messages"] = array;
            Json::Value options;
            options["temperature"] = _config.temperature;
            options["num_ctx"] = _config.max_tokens;
            out_json["options"] = options;
            Json::FastWriter writer;
            std::string out_string = writer.write(out_json);
            httplib::Client client(_model.endpoint);
            httplib::Headers headers = {
                {"Content-Type", "application/json"}
            };
            client.set_connection_timeout(30,0);
            client.set_read_timeout(60,0);
            auto response = client.Post("/api/chat",headers,out_string,"application/json");
            if(!response || response->status != 200)
            {
                logger(ns_log::ERROR)<<"client Post失败!";
                return "";
            }
            Json::Reader reader;
            Json::Value injson;
            if(!reader.parse(response->body,injson) || !injson.isObject())
            {
                logger(ns_log::ERROR)<<"json解析失败!";
                return "";
            }
            std::string in = injson["message"]["content"].asString();
            if(in.empty())
            {
                logger(ns_log::ERROR)<<"json解析失败,没有正文!";
                return "";
            }
            return in;
        }
        std::string SendMessageStream(const std::vector<Message>& messages)override
        {
            if(!_is_init)
            {
                logger(ns_log::ERROR)<<"provider未初始化!";
                return "";
            }

            Json::Value out_json;
            Json::Value array(Json::arrayValue);
            for(auto & it : messages)
            {
                Json::Value msg;
                msg["role"] = it.role;
                msg["content"] = it.content;
                array.append(msg);
            }
            out_json["model"] = _model.model_name;
            out_json["messages"] = array;
            out_json["stream"] = true;
            Json::Value options;
            options["temperature"] = _config.temperature;
            options["num_ctx"] = _config.max_tokens;
            out_json["options"] = options;

            Json::FastWriter writer;
            std::string body_str = writer.write(out_json);

            httplib::Client client(_model.endpoint);
            client.set_connection_timeout(30,0);
            client.set_read_timeout(300,0);

            httplib::Headers headers = {
                {"Content-Type", "application/json"}
            };

            std::string buffer;
            bool has_error = false;
            std::string result;

            httplib::Request req;
            req.method = "POST";
            req.path = "/api/chat";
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

                    if(event.find("data: ") == 0)
                    {
                        std::string payload = event.substr(6);

                        if(payload == "[DONE]")
                        {
                            _cb("",true);
                            return true;
                        }

                        Json::Reader reader;
                        Json::Value chunk;
                        if(reader.parse(payload,chunk))
                        {
                            std::string content = chunk["message"]["content"].asString();
                            if(!content.empty())
                            {
                                result += content;
                                _cb(content,false);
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
                    logger(ns_log::ERROR)<<"client Post失败! status="<<resp.status;
                    return false;
                }
                return true;
            };

            auto res = client.send(req);
            if(!res || has_error)
            {
                if(!has_error)
                {
                    logger(ns_log::ERROR)<<"client Post失败!";
                }
                return "";
            }

            return result;
        }
    };
};
