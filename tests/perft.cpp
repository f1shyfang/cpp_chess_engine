#include "../src/position.h"
#include <chrono>
#include <iostream>
#include <string>
#include <vector>

// Standard perft (leaf-node counter). The gold-standard correctness test for
// a chess move generator: it must exactly match published node counts.
static uint64_t perft(Position& pos, int depth) {
    if (depth == 0) return 1;
    std::vector<Move> moves;
    pos.generate_legal_moves(moves);
    if (depth == 1) return moves.size();
    uint64_t nodes = 0;
    for (const auto& m : moves) {
        auto st = pos.make_move(m);
        nodes += perft(pos, depth - 1);
        pos.unmake_move(m, st);
    }
    return nodes;
}

static std::string move_str(const Move& m) {
    auto sq = [](Square s) {
        std::string r;
        r += static_cast<char>('a' + Bitboards::file(s));
        r += static_cast<char>('1' + Bitboards::rank(s));
        return r;
    };
    std::string s = sq(m.from()) + sq(m.to());
    if (m.is_promotion()) {
        const char* p = "  nbrq";
        s += p[m.promotion()];
    }
    return s;
}

// Perft divide: per-root-move node counts, useful for debugging discrepancies.
static void perft_divide(Position& pos, int depth) {
    std::vector<Move> moves;
    pos.generate_legal_moves(moves);
    uint64_t total = 0;
    for (const auto& m : moves) {
        auto st = pos.make_move(m);
        const uint64_t n = (depth <= 1) ? 1 : perft(pos, depth - 1);
        pos.unmake_move(m, st);
        std::cout << "  " << move_str(m) << ": " << n << "\n";
        total += n;
    }
    std::cout << "  total: " << total << "\n";
}

struct Case {
    std::string name;
    std::string fen;
    std::vector<std::pair<int, uint64_t>> expect;
};

int main(int argc, char** argv) {
    Bitboards::init();

    // Standard perft positions with published node counts (Chess Programming Wiki).
    const std::vector<Case> cases = {
        {"startpos", "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
         {{1, 20}, {2, 400}, {3, 8902}, {4, 197281}, {5, 4865609}}},
        {"kiwipete", "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
         {{1, 48}, {2, 2039}, {3, 97862}, {4, 4085603}}},
        {"position3", "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1",
         {{1, 14}, {2, 191}, {3, 2812}, {4, 43238}, {5, 674624}}},
        {"position4", "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1",
         {{1, 6}, {2, 264}, {3, 9467}, {4, 422333}}},
        {"position5", "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8",
         {{1, 44}, {2, 1486}, {3, 62379}, {4, 2103487}}},
        {"position6",
         "r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10",
         {{1, 46}, {2, 2079}, {3, 89890}, {4, 3894594}}},
    };

    if (argc >= 3 && std::string(argv[1]) == "divide") {
        // Usage: perft_test divide <depth> [fen...]
        const int depth = std::stoi(argv[2]);
        std::string fen = (argc >= 4) ? argv[3] : cases[0].fen;
        Position pos;
        pos.set_fen(fen);
        perft_divide(pos, depth);
        return 0;
    }

    std::cout << "Running Perft Tests...\n\n";
    bool all_ok = true;
    for (const auto& c : cases) {
        std::cout << c.name << ": " << c.fen << "\n";
        Position pos;
        pos.set_fen(c.fen);
        for (const auto& [depth, expected] : c.expect) {
            const auto start = std::chrono::high_resolution_clock::now();
            const uint64_t nodes = perft(pos, depth);
            const auto end = std::chrono::high_resolution_clock::now();
            const auto ms =
                std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
            const bool ok = (nodes == expected);
            all_ok = all_ok && ok;
            std::cout << "  perft(" << depth << ") = " << nodes
                      << (ok ? "  [PASS]" : "  [FAIL] expected " + std::to_string(expected))
                      << "  (" << ms << "ms)\n";
            if (!ok) break;  // deeper depths will also fail; skip
        }
        std::cout << "\n";
    }

    std::cout << (all_ok ? "ALL PERFT TESTS PASSED\n" : "PERFT TESTS FAILED\n");
    return all_ok ? 0 : 1;
}
