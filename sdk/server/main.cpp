#include "ChatServer.hpp"
#include "manager/DataManager.hpp"
#include "manager/SessionManager.hpp"
#include "manager/LLMManager.hpp"
#include <cstdlib>
#include <iostream>

int main()
{
    const char* port_str = std::getenv("AI_SERVER_PORT");
    int port = port_str ? std::atoi(port_str) : 8080;

    const char* db_path = std::getenv("AI_DB_PATH");
    std::string db = db_path ? db_path : "./data/ai_access.db";

    ns_ai_access::DataManager dm;
    if (!dm.Initialize(db)) {
        std::cerr << "Failed to initialize database" << std::endl;
        return 1;
    }

    ns_ai_access::SessionManager sm(&dm);
    ns_ai_access::LLMManager lm;

    ChatServer server(&sm, &lm);
    std::cout << "Server starting on port " << port << "..." << std::endl;
    if (!server.Start(port)) {
        std::cerr << "Failed to start server" << std::endl;
        return 1;
    }
    return 0;
}
