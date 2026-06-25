#include "search_engine.h"
#include <algorithm>
#include <chrono>
#include <climits>
#include <cstdint>
#include <sstream>
#include <vector>

namespace {

std::string move_to_uci(const Move& m, const Position& pos) {
    (void)pos;
    Square from = m.from();
    Square to = m.to();
    std::string u;
    u += static_cast<char>('a' + Bitboards::file(from));
    u += static_cast<char>('1' + Bitboards::rank(from));
    u += static_cast<char>('a' + Bitboards::file(to));
    u += static_cast<char>('1' + Bitboards::rank(to));
    if (m.is_promotion()) {
        switch (m.promotion()) {
            case KNIGHT: u += 'n'; break;
            case BISHOP: u += 'b'; break;
            case ROOK:   u += 'r'; break;
            case QUEEN:  u += 'q'; break;
            default: break;
        }
    }
    return u;
}

std::string format_score(int score) {
    if (score >= 45000) {
        int m = (MATE_SCORE - score + 150) / 200;
        if (m < 1) m = 1;
        return "score mate " + std::to_string(m);
    }
    if (score <= -45000) {
        int m = (MATE_SCORE + score + 150) / 200;
        if (m < 1) m = 1;
        return "score mate " + std::to_string(-m);
    }
    int cp = score;
    if (cp > 10000)  cp = 10000;
    if (cp < -10000) cp = -10000;
    return "score cp " + std::to_string(cp);
}

}  // namespace

void SearchEngine::new_game() {
    engine_.clear_tt();
    engine_.clear_heuristics();
    book_.reload();
}

void SearchEngine::go(Position work, UciGoParams gp,
                      std::atomic<bool>& stop, std::atomic<bool>& ponder_hit,
                      const std::function<void(const std::string&)>& out) {
    using clock = std::chrono::steady_clock;
    const auto t0 = clock::now();

    const int64_t node_cap = gp.nodes_limit > 0 ? gp.nodes_limit : int64_t(-1);
    struct LimGuard {
        Search& eng;
        LimGuard(Search& e, std::atomic<bool>* s, int64_t nodes) : eng(e) { eng.set_uci_limits(s, nodes); }
        ~LimGuard() { eng.clear_uci_limits(); eng.clear_deadline(); }
    } lim(engine_, &stop, node_cap);
    (void)lim;

    if (gp.movetime_ms > 0 && !gp.infinite && !gp.ponder) {
        engine_.set_deadline_ms(gp.movetime_ms);
    }

    std::vector<Move> roots;
    work.generate_legal_moves(roots);
    if (roots.empty()) {
        out("info depth 0 score cp 0 nodes 0 time 0 nps 0 hashfull 0 pv");
        out("bestmove (none)");
        return;
    }

    Move best = roots[0];
    engine_.reset_stats();

    // options_ is guaranteed non-null when go() is called (UCI::run() binds it).
    const UciOptions& options = *options_;

    book_.set_enabled(options.own_book);
    if (options.own_book && options.multipv == 1 && gp.search_moves.empty()) {
        Move bm;
        if (book_.probe(work, bm)) {
            const auto elapsed_ms =
                std::chrono::duration_cast<std::chrono::milliseconds>(clock::now() - t0).count();
            std::ostringstream info;
            info << "info depth 1 seldepth 1 multipv 1 " << format_score(0) << " nodes 0 nps 0 time "
                 << elapsed_ms << " hashfull 0 pv " << move_to_uci(bm, work);
            out(info.str());
            std::ostringstream bm_line;
            bm_line << "bestmove " << move_to_uci(bm, work);
            if (gp.ponder && options.ponder_option) {
                Position after = work;
                after.make_move(bm);
                std::vector<Move> opp;
                after.generate_legal_moves(opp);
                if (!opp.empty()) {
                    bm_line << " ponder " << move_to_uci(opp[0], after);
                }
            }
            out(bm_line.str());
            return;
        }
    }

    const int kMaxDepth = 64;
    const int kSignalMaxDepth = 256;
    int d = 1;
    int prev_score = 0;
    Move prev_iter_best{};

    const bool signal_driven = is_infinite_search(gp, options.ponder_option);

    const std::vector<Move>* restrict_ptr =
        gp.search_moves.empty() ? nullptr : &gp.search_moves;

    for (;;) {
        if ((stop || ponder_hit) && d > 1) {
            break;
        }

        int target = d;
        if (gp.depth_cap > 0 && target > gp.depth_cap) {
            break;
        }
        if (!signal_driven && target > kMaxDepth) {
            break;
        }
        if (signal_driven && target > kSignalMaxDepth) {
            break;
        }

        if (gp.movetime_ms > 0) {
            const auto elapsed =
                std::chrono::duration_cast<std::chrono::milliseconds>(clock::now() - t0).count();
            if (elapsed >= gp.movetime_ms && d > 1) {
                break;
            }
        }

        std::vector<std::pair<Move, int>> multi;
        const int mpv = std::max(1, options.multipv);
        int ra = -INF;
        int rb = INF;
        if (mpv == 1 && target >= 4 && std::abs(prev_score) < 40000) {
            const int margin = 32 + target * 4;
            ra = prev_score - margin;
            rb = prev_score + margin;
        }
        const Move* root_hint =
            (mpv == 1 && target > 1 && prev_iter_best.data != 0) ? &prev_iter_best : nullptr;
        auto pr = engine_.root_search(work, target, restrict_ptr, mpv > 1 ? &multi : nullptr, mpv, ra, rb,
                                      root_hint);
        if (mpv == 1 && target >= 4 && ra > -INF + 1000 &&
            (pr.second <= ra || pr.second >= rb)) {
            pr = engine_.root_search(work, target, restrict_ptr, nullptr, mpv, -INF, INF, root_hint);
        }

        const bool interrupted = stop.load(std::memory_order_relaxed) ||
                                 ponder_hit.load(std::memory_order_relaxed);
        if (interrupted && target > 1) {
            break;
        }

        prev_score = pr.second;
        prev_iter_best = pr.first;
        Move mv = pr.first;
        best = mv;

        const auto elapsed_ms =
            std::chrono::duration_cast<std::chrono::milliseconds>(clock::now() - t0).count();
        const int64_t nodes = engine_.nodes_searched();
        const int64_t nps = elapsed_ms > 0 ? (nodes * 1000) / elapsed_ms : nodes;
        const int hf = engine_.hashfull_permille();
        const int sd = std::max(target, engine_.seldepth_peak());

        auto pv_string = [&](const Move& first) {
            std::string s = move_to_uci(first, work);
            Position after = work;
            after.make_move(first);
            const std::vector<Move> rest = engine_.extract_pv(after, 31);
            for (const Move& m : rest) {
                s += ' ';
                s += move_to_uci(m, after);
                after.make_move(m);
            }
            return s;
        };

        if (mpv > 1 && !multi.empty()) {
            int pv_index = 1;
            for (const auto& entry : multi) {
                std::ostringstream info;
                info << "info depth " << target << " seldepth " << sd << " multipv " << pv_index++
                     << " " << format_score(entry.second) << " nodes " << nodes << " nps " << nps << " time "
                     << elapsed_ms << " hashfull " << hf << " pv " << pv_string(entry.first);
                out(info.str());
            }
        } else {
            std::ostringstream info;
            info << "info depth " << target << " seldepth " << sd << " multipv 1 " << format_score(pr.second)
                 << " nodes " << nodes << " nps " << nps << " time " << elapsed_ms << " hashfull " << hf << " pv "
                 << pv_string(best);
            out(info.str());
        }

        if (gp.mate_limit > 0) {
            if (std::abs(pr.second) >= 45000) {
                break;
            }
            if (target >= gp.mate_limit * 4) {
                break;
            }
        }

        if (gp.depth_cap > 0 && target >= gp.depth_cap && !gp.infinite && !signal_driven) {
            break;
        }
        if (gp.movetime_ms > 0) {
            const auto elapsed =
                std::chrono::duration_cast<std::chrono::milliseconds>(clock::now() - t0).count();
            if (elapsed >= gp.movetime_ms) {
                break;
            }
        }
        if (!signal_driven && gp.depth_cap == 0 && gp.movetime_ms == 0 && gp.nodes_limit == 0 &&
            gp.mate_limit == 0) {
            break;
        }
        if (gp.nodes_limit > 0 && nodes >= gp.nodes_limit) {
            break;
        }

        if (signal_driven) {
            if (stop || ponder_hit) {
                break;
            }
        }

        ++d;
    }

    std::ostringstream bm_line;
    bm_line << "bestmove " << move_to_uci(best, work);
    if (gp.ponder && options.ponder_option) {
        Position after = work;
        after.make_move(best);
        std::vector<Move> opp;
        after.generate_legal_moves(opp);
        if (!opp.empty()) {
            const Move pd = opp[0];
            bm_line << " ponder " << move_to_uci(pd, after);
        }
    }
    out(bm_line.str());
}
