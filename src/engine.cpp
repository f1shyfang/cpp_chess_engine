#include "engine.h"

Engine::Engine() {}

void Engine::init() {
    Bitboards::init();
    pos.set_fen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
}
