#pragma once

#include "position.h"
#include "search.h"

class Engine {
public:
    Engine();
    
    void init();
    Position& get_position() { return pos; }
    Search& get_search() { return search_engine; }
    
private:
    Position pos;
    Search search_engine;
};
