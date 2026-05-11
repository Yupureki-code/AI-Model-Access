#include "../providers/DeepSeekProvider.hpp"
#include <memory>

using namespace ns_ai_access;

int main()
{
    std::shared_ptr<LLMProvider> ds = std::make_shared<DeepSeekProvider>();
    ds->Init("deepseek-v4-pro", "https://api.deepseek.com", Config(0,2048));
    std::string out = ds->SendMessage({Message("user","你是谁?")});
    std::cout<<"deepseek say:"<<out<<std::endl;
    return 0;
}