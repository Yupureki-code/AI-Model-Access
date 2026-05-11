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
        GEMINI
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
        Message(const std::string& _role,const std::string& _content)
        :role(_role),content(_content)
        {
        }
    };
    struct Session
    {
        struct LLMModel model;
        std::vector<Message> messages;
        time_t created_at;
        time_t updated_at;
    };
    class LLMProvider
    {
    public:
        virtual ~LLMProvider() = default;
        virtual void Init(const std::string& model_name
                         ,const std::string& endpoint
                         ,const Config& config
                         ,bool isremote = true) = 0;
        void ChangeConfig(const double& temperature,const int& max_tokens)
        {
            _config.temperature = temperature;
            _config.max_tokens = max_tokens;
        }
        virtual std::string SendMessage(const std::vector<Message>& messages) = 0;
    protected:
        LLMModel _model;
        Config _config;
        std::string _api_key;
        bool _is_init = false;
    };
};
