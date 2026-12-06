#include "../src/position.h"
#include "../src/search.h"
#include <chrono>
#include <iostream>
#include <iomanip>

void benchmark_movegen() {
    std::cout << "\n=== Move Generation Benchmark ===\n";

    Bitboards::init();
    Position pos;
    pos.set_fen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");

    uint64_t total_moves = 0;
    auto start = std::chrono::high_resolution_clock::now();

    for (int i = 0; i < 100000; i++) {
        std::vector<Move> moves;
        pos.generate_legal_moves(moves);
        total_moves += moves.size();
    }

    auto end = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);

    std::cout << "Total moves: " << total_moves << "\n";
    std::cout << "Time: " << duration.count() << "ms\n";
    std::cout << "Moves per ms: " << (total_moves / (double)duration.count()) << "\n";
}

void benchmark_search() {
    std::cout << "\n=== Search Benchmark ===\n";

    Bitboards::init();
    Position pos;
    pos.set_fen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    Search search;

    for (int depth = 1; depth <= 3; depth++) {
        auto start = std::chrono::high_resolution_clock::now();
        search.reset_stats();

        int score = search.search(pos, depth);

        auto end = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);

        uint64_t nodes = search.nodes_searched();
        double nps = nodes / (duration.count() / 1000.0);

        std::cout << "Depth " << depth << ": ";
        std::cout << nodes << " nodes, ";
        std::cout << duration.count() << "ms, ";
        std::cout << std::fixed << std::setprecision(0) << nps << " NPS\n";
    }
}

int main() {
    benchmark_movegen();
    benchmark_search();

    return 0;
}
