#include "../src/engine.h"
#include <chrono>
#include <iostream>

struct PerftResult {
    uint64_t nodes;
    uint64_t captures;
    uint64_t en_passant;
    uint64_t castles;
    uint64_t promotions;
    uint64_t checks;
    uint64_t checkmates;
};

PerftResult perft(Position& pos, int depth) {
    PerftResult result = {0, 0, 0, 0, 0, 0, 0};
    
    if (depth == 0) {
        result.nodes = 1;
        return result;
    }
    
    std::vector<Move> moves;
    pos.generate_legal_moves(moves);
    
    for (const auto& move : moves) {
        pos.make_move(move);
        
        if (depth == 1) {
            result.nodes++;
            if (move.is_capture()) result.captures++;
        } else {
            PerftResult sub = perft(pos, depth - 1);
            result.nodes += sub.nodes;
            result.captures += sub.captures;
        }
        
        pos.unmake_move(move);
    }
    
    return result;
}

void run_perft_tests() {
    std::cout << "Running Perft Tests...\n\n";
    
    Engine engine;
    engine.init();
    Position& pos = engine.get_position();
    
    // Test position 1: Starting position
    pos.set_fen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    
    std::vector<std::pair<int, uint64_t>> tests = {
        {1, 20},
        {2, 400},
        {3, 5362},
    };
    
    for (auto [depth, expected] : tests) {
        auto start = std::chrono::high_resolution_clock::now();
        PerftResult result = perft(pos, depth);
        auto end = std::chrono::high_resolution_clock::now();
        
        auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
        
        std::cout << "Perft(" << depth << "): " << result.nodes << " nodes";
        if (result.nodes == expected) {
            std::cout << " [PASS]";
        } else {
            std::cout << " [FAIL] Expected: " << expected;
        }
        std::cout << " Time: " << duration.count() << "ms\n";
    }
}

int main() {
    run_perft_tests();
    return 0;
}
