// make/unmake regression test.
//
// Section 1: Perft via make/unmake (standard + shuffled move ordering).
// Section 2: FEN round-trip — play N random plies then unmake back to start,
//             assert get_fen() and zobrist_key() are fully restored.
// Section 3: Chess960 castling — make/unmake a castling move, assert FEN and
//             zobrist are restored (and the position changed while moved).

#include "../src/position.h"
#include <algorithm>
#include <chrono>
#include <iostream>
#include <random>
#include <string>
#include <vector>

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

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

// Standard perft (identical to perft.cpp).
static uint64_t perft(Position& pos, int depth) {
    if (depth == 0) return 1;
    std::vector<Move> moves;
    pos.generate_legal_moves(moves);
    if (depth == 1) return static_cast<uint64_t>(moves.size());
    uint64_t nodes = 0;
    for (const auto& m : moves) {
        auto st = pos.make_move(m);
        nodes += perft(pos, depth - 1);
        pos.unmake_move(m, st);
    }
    return nodes;
}

// Shuffled perft: same node count as perft(), but exercises unmake in random
// orderings.  Uses a caller-supplied rng so the sequence is deterministic.
static uint64_t perft_shuffled(Position& pos, int depth, std::mt19937& rng) {
    if (depth == 0) return 1;
    std::vector<Move> moves;
    pos.generate_legal_moves(moves);
    std::shuffle(moves.begin(), moves.end(), rng);
    if (depth == 1) return static_cast<uint64_t>(moves.size());
    uint64_t nodes = 0;
    for (const auto& m : moves) {
        auto st = pos.make_move(m);
        nodes += perft_shuffled(pos, depth - 1, rng);
        pos.unmake_move(m, st);
    }
    return nodes;
}

// ---------------------------------------------------------------------------
// Section 1
// ---------------------------------------------------------------------------

static bool run_perft_section() {
    struct Case {
        std::string name;
        std::string fen;
        std::vector<std::pair<int, uint64_t>> expect;
        // Shuffled stress-test at this depth (same expected count).
        int shuffle_depth;
        uint64_t shuffle_expect;
    };

    const std::vector<Case> cases = {
        {"startpos",
         "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
         {{1, 20}, {2, 400}, {3, 8902}, {4, 197281}, {5, 4865609}},
         3, 8902},
        {"kiwipete",
         "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
         {{1, 48}, {2, 2039}, {3, 97862}, {4, 4085603}},
         3, 97862},
    };

    bool all_ok = true;
    std::cout << "=== Section 1: Perft via make/unmake ===\n\n";

    for (const auto& c : cases) {
        std::cout << c.name << ":\n";
        Position pos;
        pos.set_fen(c.fen);
        bool pos_ok = true;

        for (auto [depth, expected] : c.expect) {
            const auto t0 = std::chrono::high_resolution_clock::now();
            const uint64_t nodes = perft(pos, depth);
            const auto t1 = std::chrono::high_resolution_clock::now();
            const long ms =
                std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count();
            const bool ok = (nodes == expected);
            all_ok = all_ok && ok;
            pos_ok = pos_ok && ok;
            std::cout << "  perft(" << depth << ") = " << nodes
                      << (ok ? "  [PASS]"
                              : "  [FAIL expected " + std::to_string(expected) + "]")
                      << "  (" << ms << "ms)\n";
            if (!ok) break;
        }

        // Shuffled variant — only run if the standard pass was clean.
        if (pos_ok) {
            std::mt19937 rng(0xDEADBEEF);
            Position pos2;
            pos2.set_fen(c.fen);
            const uint64_t nodes = perft_shuffled(pos2, c.shuffle_depth, rng);
            const bool ok = (nodes == c.shuffle_expect);
            all_ok = all_ok && ok;
            std::cout << "  perft_shuffled(" << c.shuffle_depth << ") = " << nodes
                      << (ok ? "  [PASS]"
                              : "  [FAIL expected " + std::to_string(c.shuffle_expect) + "]")
                      << "\n";
        }
        std::cout << "\n";
    }
    return all_ok;
}

// ---------------------------------------------------------------------------
// Section 2
// ---------------------------------------------------------------------------

static bool run_fen_roundtrip_section() {
    std::cout << "=== Section 2: FEN round-trip ===\n\n";

    const std::vector<std::pair<std::string, std::string>> cases = {
        {"startpos", "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"},
        {"kiwipete",
         "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1"},
    };

    bool all_ok = true;
    std::mt19937 rng(0xC0FFEE);
    constexpr int PLIES = 20;

    for (const auto& [name, start_fen] : cases) {
        Position pos;
        pos.set_fen(start_fen);
        const std::string orig_fen = pos.get_fen();
        const uint64_t orig_key = pos.zobrist_key();

        // Play random legal moves.
        std::vector<std::pair<Move, Position::State>> played;
        played.reserve(PLIES);
        for (int i = 0; i < PLIES; ++i) {
            std::vector<Move> moves;
            pos.generate_legal_moves(moves);
            if (moves.empty()) break;
            std::uniform_int_distribution<int> dist(0, static_cast<int>(moves.size()) - 1);
            const Move m = moves[dist(rng)];
            auto st = pos.make_move(m);
            played.push_back({m, st});
        }
        const int depth_reached = static_cast<int>(played.size());

        // Unmake in reverse.
        for (int i = depth_reached - 1; i >= 0; --i) {
            pos.unmake_move(played[i].first, played[i].second);
        }

        const std::string restored_fen = pos.get_fen();
        const uint64_t restored_key = pos.zobrist_key();
        const bool fen_ok = (restored_fen == orig_fen);
        const bool key_ok = (restored_key == orig_key);
        const bool ok = fen_ok && key_ok;
        all_ok = all_ok && ok;

        std::cout << name << " (" << depth_reached << " plies played+unmade): "
                  << (ok ? "[PASS]" : "[FAIL]") << "\n";
        if (!ok) {
            std::cout << "  orig_fen:     " << orig_fen << "\n";
            std::cout << "  restored_fen: " << restored_fen << "\n";
            std::cout << "  orig_key:     " << orig_key << "\n";
            std::cout << "  restored_key: " << restored_key << "\n";
        }
    }
    std::cout << "\n";
    return all_ok;
}

// ---------------------------------------------------------------------------
// Section 3
// ---------------------------------------------------------------------------

static bool run_chess960_section() {
    std::cout << "=== Section 3: Chess960 castling ===\n\n";

    // Use a stripped-down position where castling is immediately available.
    // Rooks on a1/h1, king on e1 — standard corners, but tested in Chess960 mode
    // which exercises the castle_rook_[] bookkeeping path.
    const std::string c960_fen = "r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1";

    Position pos;
    pos.set_chess960(true);
    pos.set_fen(c960_fen);

    std::vector<Move> moves;
    pos.generate_legal_moves(moves);

    std::vector<Move> castle_moves;
    for (const auto& m : moves) {
        if (m.is_castle()) {
            castle_moves.push_back(m);
        }
    }

    if (castle_moves.empty()) {
        std::cout << "  No castling move found in position: " << c960_fen
                  << "  [FAIL]\n\n";
        return false;
    }

    std::cout << "  FEN: " << c960_fen << "\n";
    std::cout << "  Chess960 mode: on\n";
    std::cout << "  Castle moves to test: " << castle_moves.size() << "\n";

    bool all_ok = true;
    for (const auto& castle_move : castle_moves) {
        pos.set_fen(c960_fen);
        const std::string orig_fen = pos.get_fen();
        const uint64_t orig_key = pos.zobrist_key();

        std::cout << "  Castle move: " << move_str(castle_move) << "\n";

        auto st = pos.make_move(castle_move);
        const std::string after_fen = pos.get_fen();

        pos.unmake_move(castle_move, st);
        const std::string restored_fen = pos.get_fen();
        const uint64_t restored_key = pos.zobrist_key();

        const bool changed = (after_fen != orig_fen);
        const bool fen_ok = (restored_fen == orig_fen);
        const bool key_ok = (restored_key == orig_key);
        const bool ok = changed && fen_ok && key_ok;
        all_ok = all_ok && ok;

        std::cout << "  After make:   " << after_fen << "\n";
        std::cout << "  Restored:     " << restored_fen << "\n";
        std::cout << "  Position changed after make: " << (changed ? "yes" : "NO -- [FAIL]") << "\n";
        std::cout << "  FEN restored:     " << (fen_ok ? "yes" : "NO -- [FAIL]") << "\n";
        std::cout << "  Zobrist restored: " << (key_ok ? "yes" : "NO -- [FAIL]") << "\n";
        if (!ok) {
            if (!fen_ok) {
                std::cout << "    expected FEN: " << orig_fen << "\n";
                std::cout << "    actual FEN:   " << restored_fen << "\n";
            }
            if (!key_ok) {
                std::cout << "    expected key: " << orig_key << "\n";
                std::cout << "    actual key:   " << restored_key << "\n";
            }
        } else {
            std::cout << "  ok\n";
        }
    }

    std::cout << "  Result: " << (all_ok ? "[PASS]" : "[FAIL]") << "\n\n";

    return all_ok;
}

// ---------------------------------------------------------------------------
// main
// ---------------------------------------------------------------------------

int main() {
    Bitboards::init();

    const bool s1 = run_perft_section();
    const bool s2 = run_fen_roundtrip_section();
    const bool s3 = run_chess960_section();

    const bool all_ok = s1 && s2 && s3;
    std::cout << (all_ok ? "ALL MAKEMOVE TESTS PASSED\n" : "MAKEMOVE TESTS FAILED\n");
    return all_ok ? 0 : 1;
}
