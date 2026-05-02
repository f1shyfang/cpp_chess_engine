#include "engine.h"
#include "uci.h"

int main() {
    Engine engine;
    engine.init();
    
    UCI uci;
    uci.run();
    
    return 0;
}
