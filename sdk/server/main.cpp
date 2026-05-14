#include "ChatServer.hpp"
#include "../manager/DataManager.hpp"
#include "../manager/SessionManager.hpp"
#include "../manager/LLMManager.hpp"
#include <cstdlib>
#include <iostream>
#include <memory>

using namespace ns_ai_access;

int main()
{
    const char* port_str = std::getenv("AI_SERVER_PORT");
    int port = port_str ? std::atoi(port_str) : 8080;

    std::string db = DB_PATH + "ai_access.db";

    std::shared_ptr<DataManager> dm = std::make_shared<DataManager>();
    if (!dm->Initialize(db)) {
        std::cerr << "Failed to initialize database" << std::endl;
        return 1;
    }

    std::shared_ptr<SessionManager> sm = std::make_shared<SessionManager>(dm);
    std::shared_ptr<LLMManager> lm = std::make_shared<LLMManager>();

    const char* deepseek_key = std::getenv("DEEPSEEK_API_KEY");
    if (deepseek_key && deepseek_key[0] != '\0') {
        lm->CreateProvider(DEEPSEEK, "deepseek-v4-pro", "https://api.deepseek.com");
        lm->CreateProvider(DEEPSEEK, "deepseek-v4-flash", "https://api.deepseek.com");
    }

    // const char* ollama_endpoint = std::getenv("OLLAMA_ENDPOINT");
    // std::string ollama_ep = ollama_endpoint ? ollama_endpoint : "http://localhost:11434";
    // int discovered = lm->DiscoverOllamaModels(ollama_ep);
    // std::cout << "Discovered " << discovered << " Ollama model(s) from " << ollama_ep << std::endl;

    std::string static_dir = STATIC_DIR;
    ChatServer server(sm, lm, static_dir);
    std::cout << "Server starting on port " << port << "..." << std::endl;
    if (!server.Start(port)) {
        std::cerr << "Failed to start server" << std::endl;
        return 1;
    }
    return 0;
}