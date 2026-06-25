#include "bitboard.h"
#include "uci.h"

int main() {
    Bitboards::init();

    UCI uci;
    uci.run();
    
    return 0;
}
