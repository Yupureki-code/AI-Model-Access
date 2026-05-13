#pragma once
#define CPPHTTPLIB_OPENSSL_SUPPORT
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
#include <sstream>

namespace ns_ai_access
{
    struct Config
    {
        double temperature = 0.7;
        int max_tokens = 2048;
        Config() = default;
        Config(const double& _temperature,const int& _max_tokens)
        {
            temperature = _temperature;
            max_tokens = _max_tokens;
        }
    };
    enum LLMProviders
    {
        DEEPSEEK,
        CHATGPT,
        GEMINI,
        OLLAMA
    };
    struct LLMModel
    {
        std::string model_name;
        LLMProviders provider;
        std::string endpoint;
    };
    struct Message
    {
        std::string id;
        std::string role;
        std::string content;
        time_t timestamp;
        Message() = default;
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
    struct Session
    {
        std::string id;
        struct LLMModel model;
        std::vector<Message> messages;
        time_t created_at;
        time_t updated_at;
    };
    class LLMProvider
    {
    private:
        using StreamCallBack = std::function<void(const std::string&,bool)>;
    public:
        virtual ~LLMProvider() = default;
        virtual void Init(const std::string& model_name
                         ,const std::string& endpoint
                         ,const Config& config) = 0;
        void ChangeConfig(const double& temperature,const int& max_tokens)
        {
            _config.temperature = temperature;
            _config.max_tokens = max_tokens;
        }
        void SetStreamCallBack(StreamCallBack cb)
        {
            _cb = cb;
        }
        virtual std::string SendMessage(const std::vector<Message>& messages) = 0;
        virtual std::string SendMessageStream(const std::vector<Message>& messages) = 0;
    protected:
        LLMModel _model;
        Config _config;
        bool _is_init = false;
        StreamCallBack _cb;
    };
};
