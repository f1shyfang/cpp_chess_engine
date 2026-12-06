#include "../src/position.h"
#include "../src/search.h"
#include "../src/evaluation.h"
#include <chrono>
#include <iostream>
#include <string>
#include <vector>

static std::string uci(const Move& m) {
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

struct Tc {
    std::string fen;
    int depth;
    std::string best;  // expected UCI best move ("" = informational only)
    bool expect_mate;  // require a mate score
};

int main() {
    Bitboards::init();

    // Mix of tactical positions and mates. `best` is the expected move where
    // unambiguous; informational otherwise. Used as a regression guard.
    const std::vector<Tc> tests = {
        {"6k1/5ppp/8/8/8/8/8/R5K1 w - - 0 1", 6, "a1a8", true},          // back-rank mate in 1
        {"3qk3/8/8/8/8/8/8/3RK3 w - - 0 1", 6, "d1d8", false}, // win the queen with Rxd8+
        {"2rr3k/pp3pp1/1nnqbN1p/3pN3/2pP4/2P3Q1/PPB4P/R4RK1 w - - 0 1", 8, "g3g6", false}, // WAC.001 Qg6
        {"r3r1k1/pp3ppp/2p5/2bp4/8/2N5/PPPB1PPP/R3R1K1 w - - 0 1", 8, "", false},
        {"rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1", 8, "", false},  // speed ref
        {"r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", 8, "", false}, // Kiwipete
        {"8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1", 10, "", false},  // endgame
        {"r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10", 8, "", false},
    };

    int pass = 0, checks = 0;
    int64_t total_nodes = 0, total_ms = 0;

    for (const auto& t : tests) {
        Position pos;
        pos.set_fen(t.fen);
        Search eng;
        std::pair<Move, int> pr;
        const auto t0 = std::chrono::steady_clock::now();
        for (int d = 1; d <= t.depth; ++d) {
            eng.reset_stats();
            pr = eng.root_search(pos, d);
        }
        const auto t1 = std::chrono::steady_clock::now();
        const int64_t ms = std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count();
        const int64_t nodes = eng.nodes_searched();
        total_nodes += nodes;
        total_ms += ms;

        const std::string mv = uci(pr.first);
        std::string status;
        if (!t.best.empty()) {
            ++checks;
            const bool ok = (mv == t.best);
            if (ok) ++pass;
            status += ok ? "  [OK bm]" : "  [MISS bm expected " + t.best + "]";
        }
        if (t.expect_mate) {
            ++checks;
            const bool ok = std::abs(pr.second) >= 45000;
            if (ok) ++pass;
            status += ok ? "  [OK mate]" : "  [MISS mate]";
        }
        std::cout << "d" << t.depth << " bm=" << mv << " score=" << pr.second
                  << " nodes=" << nodes << " " << ms << "ms" << status << "\n";
    }

    const int64_t nps = total_ms > 0 ? total_nodes * 1000 / total_ms : 0;
    std::cout << "\nchecks " << pass << "/" << checks << "   total " << total_nodes
              << " nodes in " << total_ms << "ms   (" << nps << " nps)\n";
    return (pass == checks) ? 0 : 1;
}
