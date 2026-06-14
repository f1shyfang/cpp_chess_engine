#include "uci.h"
#include <algorithm>
#include <chrono>
#include <climits>
#include <cctype>
#include <cstring>
#include <iostream>
#include <sstream>
#include <unordered_set>
#include <utility>
#include <vector>

namespace {

std::string trim(std::string s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) {
        s.erase(0, 1);
    }
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) {
        s.pop_back();
    }
    return s;
}

std::string strip_cr(std::string s) {
    if (!s.empty() && s.back() == '\r') {
        s.pop_back();
    }
    return s;
}

Square parse_square(const std::string& s) {
    if (s.size() < 2) {
        return NO_SQUARE;
    }
    int f = s[0] - 'a';
    int r = s[1] - '1';
    if (f < 0 || f > 7 || r < 0 || r > 7) {
        return NO_SQUARE;
    }
    return Bitboards::make_square(f, r);
}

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
            case ROOK: u += 'r'; break;
            case QUEEN: u += 'q'; break;
            default: break;
        }
    }
    return u;
}

bool parse_uci_to_move(const Position& pos, const std::string& uci, Move* out) {
    if (uci.size() < 4) {
        return false;
    }
    Square from = parse_square(uci.substr(0, 2));
    Square to = parse_square(uci.substr(2, 2));
    if (from == NO_SQUARE || to == NO_SQUARE) {
        return false;
    }
    // Optional promotion suffix (5th character): n, b, r, q.
    PieceType want_promo = NO_PIECE;
    if (uci.size() >= 5) {
        switch (uci[4]) {
            case 'n': want_promo = KNIGHT; break;
            case 'b': want_promo = BISHOP; break;
            case 'r': want_promo = ROOK; break;
            case 'q': want_promo = QUEEN; break;
            default: break;
        }
    }

    std::vector<Move> legals;
    pos.generate_legal_moves(legals);
    const Move* fallback = nullptr;
    for (const Move& m : legals) {
        if (m.from() != from) {
            continue;
        }
        if (m.to() != to) {
            // Castling can be entered as either king-to-destination (e1g1) or
            // king-captures-rook (e1h1); accept whichever the GUI sends.
            if (!m.is_castle()) {
                continue;
            }
            const int back = Bitboards::rank(m.from());
            const bool kingside = Bitboards::file(m.to()) > Bitboards::file(m.from());
            const Square king_dest = Bitboards::make_square(kingside ? 6 : 2, back);
            if (to != king_dest) {
                continue;
            }
        }
        if (m.is_promotion()) {
            if (m.promotion() == want_promo) {
                if (out) *out = m;
                return true;
            }
            // Remember a promotion as fallback if no suffix was supplied.
            if (want_promo == NO_PIECE && (!fallback || m.promotion() == QUEEN)) {
                fallback = &m;
            }
            continue;
        }
        if (out) *out = m;
        return true;
    }
    if (fallback) {
        if (out) *out = *fallback;
        return true;
    }
    return false;
}

bool apply_uci_move(Position& pos, const std::string& uci) {
    Move m;
    if (!parse_uci_to_move(pos, uci, &m)) {
        return false;
    }
    pos.make_move(m);
    return true;
}

void parse_position_line(const std::string& line, Position& pos) {
    constexpr const char* kStartFen = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
    if (line.rfind("position ", 0) != 0) {
        return;
    }
    std::string rest = trim(line.substr(9));
    size_t moves_pos = rest.find(" moves ");
    std::string pos_part = moves_pos == std::string::npos ? rest : rest.substr(0, moves_pos);
    std::string moves_str = moves_pos == std::string::npos ? std::string() : rest.substr(moves_pos + 7);

    std::istringstream ps(pos_part);
    std::string kind;
    ps >> kind;
    if (kind == "startpos") {
        pos.set_fen(kStartFen);
    } else if (kind == "fen") {
        std::string board, side, castl, ep, hm = "0", fm = "1";
        ps >> board >> side >> castl >> ep;
        std::string t;
        if (ps >> t) {
            hm = t;
            if (ps >> t) {
                fm = t;
            }
        }
        pos.set_fen(board + " " + side + " " + castl + " " + ep + " " + hm + " " + fm);
    }

    if (!moves_str.empty()) {
        std::istringstream ms(moves_str);
        std::string uci_move;
        while (ms >> uci_move) {
            apply_uci_move(pos, uci_move);
        }
    }
}

bool is_go_keyword(const std::string& s) {
    static const std::unordered_set<std::string> k{
        "searchmoves", "ponder",  "wtime",     "btime",  "winc",       "binc",
        "movestogo",   "depth",   "nodes",     "mate",   "movetime",   "infinite",
        "bmovestogo",
    };
    return k.count(s) != 0;
}

std::string format_score(int score) {
    if (score >= 45000) {
        int m = (MATE_SCORE - score + 150) / 200;
        if (m < 1) {
            m = 1;
        }
        return "score mate " + std::to_string(m);
    }
    if (score <= -45000) {
        int m = (MATE_SCORE + score + 150) / 200;
        if (m < 1) {
            m = 1;
        }
        return "score mate " + std::to_string(-m);
    }
    int cp = score;
    if (cp > 10000) {
        cp = 10000;
    }
    if (cp < -10000) {
        cp = -10000;
    }
    return "score cp " + std::to_string(cp);
}

int allocate_time_ms(int wtime, int btime, int winc, int binc, int movestogo, Color stm,
                     int overhead) {
    const int time = stm == WHITE ? wtime : btime;
    const int inc = stm == WHITE ? winc : binc;
    if (time <= 0) {
        return 0;
    }
    // Estimate moves remaining; use the supplied movestogo or a sudden-death
    // heuristic.
    const int mtg = movestogo > 0 ? movestogo : 30;
    int64_t budget = static_cast<int64_t>(time) / mtg + static_cast<int64_t>(inc) * 3 / 4;
    // Never commit more than ~80% of the remaining clock to one move.
    const int64_t cap = static_cast<int64_t>(time) * 4 / 5;
    if (budget > cap) {
        budget = cap;
    }
    budget -= overhead;
    if (budget < 1) {
        budget = 1;
    }
    if (budget > INT_MAX) {
        budget = INT_MAX;
    }
    return static_cast<int>(budget);
}

}  // namespace

void UCI::send_line(const std::string& line) {
    std::cout << line << '\n' << std::flush;
}

void UCI::send_info_string(const std::string& msg) {
    if (!debug_mode) {
        return;
    }
    send_line("info string " + msg);
}

void UCI::join_worker_if_needed() {
    if (worker.joinable()) {
        worker.join();
    }
}

void UCI::run() {
    std::ios::sync_with_stdio(false);
    std::string line;
    while (std::getline(std::cin, line)) {
        line = trim(strip_cr(line));
        if (line.empty()) {
            continue;
        }

        std::istringstream ss(line);
        std::string cmd;
        ss >> cmd;

        if (cmd == "uci") {
            handle_uci();
        } else if (cmd == "debug") {
            handle_debug(line);
        } else if (cmd == "isready") {
            handle_isready();
        } else if (cmd == "setoption") {
            handle_setoption(line);
        } else if (cmd == "register") {
            handle_register(line);
        } else if (cmd == "ucinewgame") {
            handle_ucinewgame();
        } else if (cmd == "position") {
            join_worker_if_needed();
            handle_position(line);
        } else if (cmd == "go") {
            handle_go(line);
        } else if (cmd == "stop") {
            handle_stop();
        } else if (cmd == "ponderhit") {
            handle_ponderhit();
        } else if (cmd == "d") {
            join_worker_if_needed();
            handle_print_board();
        } else if (cmd == "quit") {
            join_worker_if_needed();
            break;
        }
    }
}

void UCI::handle_uci() {
    send_line("id name Chess Solver 2.0");
    send_line("id author Chess Solver Project");
    send_line("option name Hash type spin default 16 min 1 max 33554432");
    send_line("option name Threads type spin default 1 min 1 max 512");
    send_line("option name MultiPV type spin default 1 min 1 max 500");
    send_line("option name Ponder type check default true");
    send_line("option name UCI_AnalyseMode type check default false");
    send_line("option name UCI_Chess960 type check default false");
    send_line("option name Move Overhead type spin default 30 min 0 max 5000");
    send_line("option name Clear Hash type button");
    send_line("option name OwnBook type check default true");
    send_line("option name Book File type string default");
    send_line("option name FutilityMargin type spin default 100 min 50 max 200");
    send_line("option name FutilityHistory type spin default 2800 min 0 max 20000");
    send_line("option name QSSeePruneDepth type spin default 3 min 2 max 6");
    send_line("uciok");
}

void UCI::handle_isready() {
    join_worker_if_needed();
    send_line("readyok");
}

void UCI::handle_debug(const std::string& line) {
    std::istringstream ss(line);
    std::string d, mode;
    ss >> d >> mode;
    if (mode == "on") {
        debug_mode = true;
    } else if (mode == "off") {
        debug_mode = false;
    }
}

void UCI::handle_setoption(const std::string& line) {
    const char kPref[] = "setoption name ";
    const size_t p = line.find(kPref);
    if (p == std::string::npos) {
        return;
    }
    const size_t name_start = p + std::strlen(kPref);
    size_t vpos = line.find(" value ", name_start);
    std::string name = trim(vpos == std::string::npos ? line.substr(name_start) : line.substr(name_start, vpos - name_start));
    std::string value = vpos == std::string::npos ? std::string() : trim(line.substr(vpos + 7));

    try {
        if (name == "Hash") {
            engine.resize_hash_mb(std::stoi(value));
        } else if (name == "Threads") {
            engine.set_threads(std::stoi(value));
        } else if (name == "MultiPV") {
            int m = std::stoi(value);
            if (m < 1) {
                m = 1;
            }
            if (m > 500) {
                m = 500;
            }
            multipv = m;
        } else if (name == "Ponder") {
            ponder_option = (value == "true");
        } else if (name == "UCI_AnalyseMode") {
            analyse_mode = (value == "true");
        } else if (name == "UCI_Chess960") {
            chess960 = (value == "true");
            pos.set_chess960(chess960);
        } else if (name == "Move Overhead") {
            int mo = std::stoi(value);
            if (mo < 0) mo = 0;
            if (mo > 5000) mo = 5000;
            move_overhead = mo;
        } else if (name == "Clear Hash") {
            engine.clear_tt();
        } else if (name == "OwnBook") {
            own_book = (value == "true");
        } else if (name == "Book File") {
            book.set_path(value);
        } else if (name == "FutilityMargin") {
            engine.set_futility_margin_pct(std::stoi(value));
        } else if (name == "FutilityHistory") {
            engine.set_futility_history_exempt(std::stoi(value));
        } else if (name == "QSSeePruneDepth") {
            engine.set_qs_see_prune_min_depth(std::stoi(value));
        } else {
            send_info_string("Unknown option: " + name);
        }
    } catch (...) {
        send_info_string("Bad setoption value for: " + name);
    }
}

void UCI::handle_register(const std::string& line) {
    (void)line;
}

void UCI::handle_ucinewgame() {
    join_worker_if_needed();
    engine.clear_tt();
    engine.clear_heuristics();
    book.reload();
}

void UCI::handle_position(const std::string& line) {
    parse_position_line(line, pos);
}

void UCI::handle_print_board() {
    static const char* syms = "PNBRQK";
    std::ostringstream out;
    out << "\n +---+---+---+---+---+---+---+---+\n";
    for (int rank = 7; rank >= 0; --rank) {
        for (int file = 0; file < 8; ++file) {
            const Square s = Bitboards::make_square(file, rank);
            const int pt = pos.piece_on(s);
            char c = ' ';
            if (pt != NO_PIECE) {
                c = syms[pt];
                if (pos.color_on(s) == BLACK) c = static_cast<char>(std::tolower(c));
            }
            out << " | " << c;
        }
        out << " | " << (rank + 1) << "\n +---+---+---+---+---+---+---+---+\n";
    }
    out << "   a   b   c   d   e   f   g   h\n\n";
    out << "Fen: " << pos.get_fen() << "\n";
    out << "Key: " << std::hex << pos.zobrist_key() << std::dec << "\n";
    out << "Checkers: " << (pos.is_check() ? "yes" : "no");
    send_line(out.str());
}

void UCI::handle_stop() {
    stop_requested = true;
}

void UCI::handle_ponderhit() {
    ponder_hit_requested = true;
}

void UCI::handle_go(const std::string& line) {
    join_worker_if_needed();
    stop_requested = false;
    ponder_hit_requested = false;

    UciGoParams gp;
    std::vector<std::string> search_uci;
    bool go_ok = true;

    std::vector<std::string> tok;
    {
        std::istringstream ls(line);
        std::string t;
        while (ls >> t) {
            tok.push_back(t);
        }
    }

    try {
        for (size_t i = 1; i < tok.size(); ++i) {
            const std::string& t = tok[i];
            if (t == "searchmoves") {
                while (i + 1 < tok.size() && !is_go_keyword(tok[i + 1])) {
                    search_uci.push_back(tok[++i]);
                }
                continue;
            }
            if (t == "ponder") {
                gp.ponder = true;
            } else if (t == "infinite") {
                gp.infinite = true;
            } else if (t == "depth" && i + 1 < tok.size()) {
                gp.depth_cap = std::stoi(tok[++i]);
            } else if (t == "movetime" && i + 1 < tok.size()) {
                gp.movetime_ms = std::stoi(tok[++i]);
            } else if (t == "wtime" && i + 1 < tok.size()) {
                gp.wtime = std::stoi(tok[++i]);
            } else if (t == "btime" && i + 1 < tok.size()) {
                gp.btime = std::stoi(tok[++i]);
            } else if (t == "winc" && i + 1 < tok.size()) {
                gp.winc = std::stoi(tok[++i]);
            } else if (t == "binc" && i + 1 < tok.size()) {
                gp.binc = std::stoi(tok[++i]);
            } else if (t == "nodes" && i + 1 < tok.size()) {
                gp.nodes_limit = std::stoll(tok[++i]);
            } else if (t == "mate" && i + 1 < tok.size()) {
                gp.mate_limit = std::stoi(tok[++i]);
            } else if (t == "movestogo" && i + 1 < tok.size()) {
                gp.movestogo = std::stoi(tok[++i]);
            } else if (t == "bmovestogo" && i + 1 < tok.size()) {
                (void)tok[++i];
            }
        }
    } catch (...) {
        go_ok = false;
        send_info_string("Malformed go parameters");
    }

    if (!go_ok) {
        return;
    }

    for (const std::string& u : search_uci) {
        Move m;
        if (parse_uci_to_move(pos, u, &m)) {
            gp.search_moves.push_back(m);
        }
    }

    if (gp.ponder && ponder_option) {
        if (!gp.infinite && gp.movetime_ms == 0 && gp.depth_cap == 0 && gp.nodes_limit == 0 &&
            gp.mate_limit == 0 && gp.wtime == 0 && gp.btime == 0) {
            gp.infinite = true;
        }
    }

    if (!gp.infinite && gp.movetime_ms == 0 && gp.depth_cap == 0 && gp.nodes_limit == 0 &&
        gp.mate_limit == 0 && (gp.wtime > 0 || gp.btime > 0)) {
        gp.movetime_ms = allocate_time_ms(gp.wtime, gp.btime, gp.winc, gp.binc, gp.movestogo,
                                          pos.side_to_move(), move_overhead);
    }

    if (!gp.infinite && gp.movetime_ms == 0 && gp.depth_cap == 0 && gp.nodes_limit == 0 && gp.mate_limit == 0 &&
        gp.wtime == 0 && gp.btime == 0) {
        gp.infinite = true;
    }

    Position snap = pos;
    worker = std::thread([this, snap, gp]() mutable { run_search_worker(std::move(snap), gp); });
}

void UCI::run_search_worker(Position work, UciGoParams gp) {
    using clock = std::chrono::steady_clock;
    const auto t0 = clock::now();

    const int64_t node_cap = gp.nodes_limit > 0 ? gp.nodes_limit : int64_t(-1);
    struct LimGuard {
        Search& eng;
        LimGuard(Search& e, std::atomic<bool>* s, int64_t nodes) : eng(e) { eng.set_uci_limits(s, nodes); }
        ~LimGuard() { eng.clear_uci_limits(); eng.clear_deadline(); }
    } lim(engine, &stop_requested, node_cap);
    (void)lim;

    // Hard wall-clock deadline for time-limited searches (not infinite/ponder).
    if (gp.movetime_ms > 0 && !gp.infinite && !gp.ponder) {
        engine.set_deadline_ms(gp.movetime_ms);
    }

    std::vector<Move> roots;
    work.generate_legal_moves(roots);
    if (roots.empty()) {
        send_line("info depth 0 score cp 0 nodes 0 time 0 nps 0 hashfull 0 pv");
        send_line("bestmove (none)");
        return;
    }

    Move best = roots[0];
    engine.reset_stats();

    book.set_enabled(own_book);
    if (own_book && multipv == 1 && gp.search_moves.empty()) {
        Move bm;
        if (book.probe(work, bm)) {
            const auto elapsed_ms =
                std::chrono::duration_cast<std::chrono::milliseconds>(clock::now() - t0).count();
            std::ostringstream info;
            info << "info depth 1 seldepth 1 multipv 1 " << format_score(0) << " nodes 0 nps 0 time "
                 << elapsed_ms << " hashfull 0 pv " << move_to_uci(bm, work);
            send_line(info.str());
            std::ostringstream out;
            out << "bestmove " << move_to_uci(bm, work);
            if (gp.ponder && ponder_option) {
                Position after = work;
                after.make_move(bm);
                std::vector<Move> opp;
                after.generate_legal_moves(opp);
                if (!opp.empty()) {
                    out << " ponder " << move_to_uci(opp[0], after);
                }
            }
            send_line(out.str());
            return;
        }
    }

    const int kMaxDepth = 64;
    const int kSignalMaxDepth = 256;
    int d = 1;
    int prev_score = 0;
    Move prev_iter_best{};

    const bool signal_driven =
        gp.infinite || (gp.ponder && ponder_option && gp.movetime_ms == 0 && gp.depth_cap == 0 &&
                        gp.nodes_limit == 0 && gp.mate_limit == 0 && !gp.infinite);

    const std::vector<Move>* restrict_ptr =
        gp.search_moves.empty() ? nullptr : &gp.search_moves;

    for (;;) {
        if ((stop_requested || ponder_hit_requested) && d > 1) {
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
        const int mpv = std::max(1, multipv);
        int ra = -INF;
        int rb = INF;
        if (mpv == 1 && target >= 4 && std::abs(prev_score) < 40000) {
            const int margin = 32 + target * 4;
            ra = prev_score - margin;
            rb = prev_score + margin;
        }
        const Move* root_hint =
            (mpv == 1 && target > 1 && prev_iter_best.data != 0) ? &prev_iter_best : nullptr;
        auto pr = engine.root_search(work, target, restrict_ptr, mpv > 1 ? &multi : nullptr, mpv, ra, rb,
                                      root_hint);
        if (mpv == 1 && target >= 4 && ra > -INF + 1000 &&
            (pr.second <= ra || pr.second >= rb)) {
            pr = engine.root_search(work, target, restrict_ptr, nullptr, mpv, -INF, INF, root_hint);
        }

        // If this iteration was cut off (deadline or stop) mid-way, its result
        // is partial and unreliable — keep the last completed iteration's move.
        const bool interrupted = stop_requested.load(std::memory_order_relaxed) ||
                                 ponder_hit_requested.load(std::memory_order_relaxed);
        if (interrupted && target > 1) {
            break;
        }

        prev_score = pr.second;
        prev_iter_best = pr.first;
        Move mv = pr.first;
        best = mv;

        const auto elapsed_ms =
            std::chrono::duration_cast<std::chrono::milliseconds>(clock::now() - t0).count();
        const int64_t nodes = engine.nodes_searched();
        const int64_t nps = elapsed_ms > 0 ? (nodes * 1000) / elapsed_ms : nodes;
        const int hf = engine.hashfull_permille();
        const int sd = std::max(target, engine.seldepth_peak());

        auto pv_string = [&](const Move& first) {
            std::string s = move_to_uci(first, work);
            Position after = work;
            after.make_move(first);
            const std::vector<Move> rest = engine.extract_pv(after, 31);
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
                send_line(info.str());
            }
        } else {
            std::ostringstream info;
            info << "info depth " << target << " seldepth " << sd << " multipv 1 " << format_score(pr.second)
                 << " nodes " << nodes << " nps " << nps << " time " << elapsed_ms << " hashfull " << hf << " pv "
                 << pv_string(best);
            send_line(info.str());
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
            if (stop_requested || ponder_hit_requested) {
                break;
            }
        }

        ++d;
    }

    std::ostringstream bm;
    bm << "bestmove " << move_to_uci(best, work);
    if (gp.ponder && ponder_option) {
        Position after = work;
        after.make_move(best);
        std::vector<Move> opp;
        after.generate_legal_moves(opp);
        if (!opp.empty()) {
            const Move pd = opp[0];
            bm << " ponder " << move_to_uci(pd, after);
        }
    }
    send_line(bm.str());
}
