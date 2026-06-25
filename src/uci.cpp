#include "uci.h"
#include "time_manager.h"
#include "uci_options.h"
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

bool parse_uci_to_move(const Position& pos, const std::string& uci, Move* out) {
    if (uci.size() < 4) {
        return false;
    }
    Square from = parse_square(uci.substr(0, 2));
    Square to = parse_square(uci.substr(2, 2));
    if (from == NO_SQUARE || to == NO_SQUARE) {
        return false;
    }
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

}  // namespace

UCI::UCI() {
    search_engine.bind_options(&options);
}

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
    options.print_options([this](const std::string& line) { send_line(line); });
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

    const OptionEffect effect = options.apply(name, value);
    switch (effect) {
        case OptionEffect::Hash:
            search_engine.search().resize_hash_mb(options.hash);
            break;
        case OptionEffect::Threads:
            search_engine.search().set_threads(options.threads);
            break;
        case OptionEffect::ClearHash:
            search_engine.search().clear_tt();
            break;
        case OptionEffect::Chess960:
            pos.set_chess960(options.chess960);
            break;
        case OptionEffect::Book:
            search_engine.book().set_path(options.book_file);
            break;
        case OptionEffect::FutilityMargin:
            search_engine.search().set_futility_margin_pct(options.futility_margin);
            break;
        case OptionEffect::FutilityHistory:
            search_engine.search().set_futility_history_exempt(options.futility_history);
            break;
        case OptionEffect::QsSeePruneDepth:
            search_engine.search().set_qs_see_prune_min_depth(options.qs_see_prune_depth);
            break;
        case OptionEffect::UnknownOption:
            send_info_string("Unknown option: " + name);
            break;
        case OptionEffect::BadValue:
            send_info_string("Bad setoption value for: " + name);
            break;
        case OptionEffect::None:
            break;
    }
}

void UCI::handle_register(const std::string& line) {
    (void)line;
}

void UCI::handle_ucinewgame() {
    join_worker_if_needed();
    search_engine.new_game();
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

    if (gp.ponder && options.ponder_option) {
        if (!gp.infinite && gp.movetime_ms == 0 && gp.depth_cap == 0 && gp.nodes_limit == 0 &&
            gp.mate_limit == 0 && gp.wtime == 0 && gp.btime == 0) {
            gp.infinite = true;
        }
    }

    if (!gp.infinite && gp.movetime_ms == 0 && gp.depth_cap == 0 && gp.nodes_limit == 0 &&
        gp.mate_limit == 0 && (gp.wtime > 0 || gp.btime > 0)) {
        gp.movetime_ms = allocate_time_ms(gp.wtime, gp.btime, gp.winc, gp.binc, gp.movestogo,
                                          pos.side_to_move(), options.move_overhead);
    }

    if (!gp.infinite && gp.movetime_ms == 0 && gp.depth_cap == 0 && gp.nodes_limit == 0 && gp.mate_limit == 0 &&
        gp.wtime == 0 && gp.btime == 0) {
        gp.infinite = true;
    }

    Position snap = pos;
    worker = std::thread([this, snap, gp]() mutable {
        search_engine.go(std::move(snap), gp, stop_requested, ponder_hit_requested,
                         [this](const std::string& ln) { send_line(ln); });
    });
}
