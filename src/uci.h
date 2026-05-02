#pragma once

#include "position.h"
#include "search.h"
#include <string>

class UCI {
public:
    void run();
    
private:
    Position pos;
    Search engine;
    
    void handle_uci();
    void handle_isready();
    void handle_position(const std::string& command);
    void handle_go(const std::string& command);
};
