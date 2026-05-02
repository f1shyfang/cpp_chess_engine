#include "search.h"
#include "evaluation.h"
#include <algorithm>
#include <array>
#include <climits>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <thread>

namespace {

constexpr uint8_t kTtExact = 0;
constexpr uint8_t kTtLower = 1;
constexpr uint8_t kTtUpper = 2;

constexpr int kPieceVal[6] = {100, 320, 330, 500, 900, 20000};
constexpr int kSeeKingVal = 20000;
constexpr int kCheckStackLimit = 8;

// Futility margins by remaining depth (index 1..3); scaled by FutilityMargin UCI option (%).
constexpr int kFutMargin[4] = {0, 200, 310, 460};

inline Color color_on_square(const Position& pos, Square s) {
    if (pos.pieces(WHITE) & Bitboards::square_bb(s)) {
        return WHITE;
    }
    return BLACK;
}

struct SEEPosition {
    Bitboard occ = 0;
    std::array<int8_t, 64> pt{};
    std::array<int8_t, 64> co{};

    void clear_sq(Square sq) {
        occ &= ~Bitboards::square_bb(sq);
        pt[static_cast<int>(sq)] = -1;
        co[static_cast<int>(sq)] = -1;
    }

    void set_sq(Square sq, PieceType piece, Color c) {
        occ |= Bitboards::square_bb(sq);
        pt[static_cast<int>(sq)] = static_cast<int8_t>(piece);
        co[static_cast<int>(sq)] = static_cast<int8_t>(c);
    }
};

void see_copy_from(const Position& pos, SEEPosition& s) {
    s.occ = pos.occupied();
    for (int i = 0; i < 64; ++i) {
        const Square sq = static_cast<Square>(i);
        if (!(s.occ & Bitboards::square_bb(sq))) {
            s.pt[i] = -1;
            s.co[i] = -1;
            continue;
        }
        s.pt[i] = static_cast<int8_t>(pos.piece_on(sq));
        s.co[i] = static_cast<int8_t>(color_on_square(pos, sq));
    }
}

bool see_attacks_square(const SEEPosition& s, Square from, Square target) {
    const int pti = s.pt[static_cast<int>(from)];
    if (pti < 0 || pti > 5) {
        return false;
    }
    const PieceType pt = static_cast<PieceType>(pti);
    const Color c = static_cast<Color>(s.co[static_cast<int>(from)]);
    const Bitboard tbb = Bitboards::square_bb(target);
    switch (pt) {
        case PAWN:
            return (Bitboards::pawn_attacks(from, c) & tbb) != 0;
        case KNIGHT:
            return (Bitboards::knight_attacks(from) & tbb) != 0;
        case BISHOP:
            return (Bitboards::bishop_attacks(from, s.occ) & tbb) != 0;
        case ROOK:
            return (Bitboards::rook_attacks(from, s.occ) & tbb) != 0;
        case QUEEN:
            return (Bitboards::queen_attacks(from, s.occ) & tbb) != 0;
        case KING:
            return (Bitboards::king_attacks(from) & tbb) != 0;
        default:
            return false;
    }
}

Bitboard see_attackers_of(const SEEPosition& s, Square target, Color byc) {
    Bitboard r = 0;
    Bitboard b = s.occ;
    while (b) {
        const Square f = static_cast<Square>(Bitboards::lsb(b));
        Bitboards::pop_lsb(b);
        if (s.co[static_cast<int>(f)] != static_cast<int8_t>(byc)) {
            continue;
        }
        if (see_attacks_square(s, f, target)) {
            r |= Bitboards::square_bb(f);
        }
    }
    return r;
}

bool see_pop_least_valuable(SEEPosition& s, Square target, Color byc, Square* out_from) {
    Bitboard cands = see_attackers_of(s, target, byc);
    if (!cands) {
        return false;
    }
    int best_val = INT_MAX;
    Square best = A1;
    Bitboard tmp = cands;
    while (tmp) {
        const Square f = static_cast<Square>(Bitboards::lsb(tmp));
        Bitboards::pop_lsb(tmp);
        const int pti = s.pt[static_cast<int>(f)];
        if (pti < 0 || pti > 5) {
            continue;
        }
        const int v = (pti == KING) ? kSeeKingVal : kPieceVal[pti];
        if (v < best_val || (v == best_val && f < best)) {
            best_val = v;
            best = f;
        }
    }
    *out_from = best;
    return true;
}

int see_swap_rec(SEEPosition& s, Square target, Color side, int depth) {
    if (depth > 32) {
        return 0;
    }
    Square from = NO_SQUARE;
    if (!see_pop_least_valuable(s, target, side, &from)) {
        return 0;
    }
    const int victim_pt = s.pt[static_cast<int>(target)];
    if (victim_pt < 0 || victim_pt > 5) {
        return 0;
    }
    const int gain = (victim_pt == KING) ? kSeeKingVal : kPieceVal[victim_pt];
    const int mover_pt = s.pt[static_cast<int>(from)];
    const int mover_co = s.co[static_cast<int>(from)];
    if (mover_pt < 0 || mover_pt > 5) {
        return 0;
    }
    s.clear_sq(from);
    s.clear_sq(target);
    s.set_sq(target, static_cast<PieceType>(mover_pt), static_cast<Color>(mover_co));
    const int sub = see_swap_rec(s, target, static_cast<Color>(1 - side), depth + 1);
    return gain - sub;
}

int see_capture(const Position& pos, const Move& m) {
    if (!m.is_capture()) {
        return 0;
    }
    const Square from = m.from();
    const Square to = m.to();
    const int cap_pt = pos.piece_on(to);
    if (cap_pt < 0 || cap_pt > 5) {
        return 0;
    }
    const int cap_val = kPieceVal[cap_pt];
    SEEPosition s;
    see_copy_from(pos, s);
    const int mover_pt = s.pt[static_cast<int>(from)];
    const int mover_co = s.co[static_cast<int>(from)];
    if (mover_pt < 0 || mover_pt > 5) {
        return 0;
    }
    s.clear_sq(from);
    s.clear_sq(to);
    s.set_sq(to, static_cast<PieceType>(mover_pt), static_cast<Color>(mover_co));
    const Color opp = static_cast<Color>(1 - pos.side_to_move());
    const int pay = see_swap_rec(s, to, opp, 0);
    return cap_val - pay;
}

int mvv_lva_key(const Position& pos, const Move& m) {
    if (!m.is_capture()) {
        return 0;
    }
    int vic = pos.piece_on(m.to());
    if (vic < 0 || vic > 5) {
        vic = PAWN;
    }
    int att = static_cast<int>(m.piece());
    if (att < 0 || att > 5) {
        att = PAWN;
    }
    return 200000 + kPieceVal[vic] * 64 - kPieceVal[att];
}

void sort_quiescence_captures(const Position& pos, std::vector<Move>& moves) {
    std::sort(moves.begin(), moves.end(), [&](const Move& a, const Move& b) {
        const int sa = a.is_capture() ? see_capture(pos, a) : -INF;
        const int sb = b.is_capture() ? see_capture(pos, b) : -INF;
        if (sa != sb) {
            return sa > sb;
        }
        return mvv_lva_key(pos, a) > mvv_lva_key(pos, b);
    });
}

int side_relative_eval(const Position& pos) {
    const int ev = Evaluation::evaluate(pos);
    return (pos.side_to_move() == WHITE) ? ev : -ev;
}

bool null_move_material_ok(const Position& pos) {
    const Bitboard occ = pos.occupied();
    const Bitboard pawns_kings = pos.pieces(PAWN) | pos.pieces(KING);
    const Bitboard material = occ & ~pawns_kings;
    return Bitboards::popcount(material) > 0;
}

bool is_killer_move(const Move killers[128][2], int ply, const Move& m) {
    if (ply < 0 || ply >= 128) {
        return false;
    }
    return m.data == killers[ply][0].data || m.data == killers[ply][1].data;
}

void sort_moves_mvv_lva(const Position& pos, std::vector<Move>& moves) {
    std::sort(moves.begin(), moves.end(), [&](const Move& a, const Move& b) {
        return mvv_lva_key(pos, a) > mvv_lva_key(pos, b);
    });
}

constexpr int kMateTtBound = 40000;

inline int mate_score_to_tt(int s, int ply) {
    if (s > kMateTtBound) {
        return s + ply;
    }
    if (s < -kMateTtBound) {
        return s - ply;
    }
    return s;
}

inline int mate_score_from_tt(int s, int ply) {
    if (s > kMateTtBound) {
        return s - ply;
    }
    if (s < -kMateTtBound) {
        return s + ply;
    }
    return s;
}

}  // namespace

Search::Search() {
    tt.reserve(131072 * 16u);
}

void Search::reset_stats() {
    node_count.store(0, std::memory_order_relaxed);
}

void Search::set_threads(int n) {
    if (n < 1) {
        n = 1;
    }
    if (n > 512) {
        n = 512;
    }
    thread_count_ = n;
}

int64_t Search::nodes_searched() const {
    return node_count.load(std::memory_order_relaxed);
}

void Search::set_uci_limits(std::atomic<bool>* stop_flag, int64_t max_nodes) {
    uci_stop_ = stop_flag;
    max_nodes_ = max_nodes;
}

void Search::clear_uci_limits() {
    uci_stop_ = nullptr;
    max_nodes_ = -1;
}

void Search::clear_heuristics() {
    std::memset(killers_, 0, sizeof(killers_));
    std::memset(history_, 0, sizeof(history_));
}

void Search::set_futility_margin_pct(int pct) {
    if (pct < 50) {
        pct = 50;
    }
    if (pct > 200) {
        pct = 200;
    }
    futility_margin_pct_ = pct;
}

void Search::set_futility_history_exempt(int v) {
    if (v < 0) {
        v = 0;
    }
    if (v > 20000) {
        v = 20000;
    }
    futility_history_exempt_ = v;
}

void Search::set_qs_see_prune_min_depth(int d) {
    if (d < 2) {
        d = 2;
    }
    if (d > 6) {
        d = 6;
    }
    qs_see_prune_min_depth_ = d;
}

bool Search::qs_prune_capture_see(const Position& pos, const Move& move, int qs_depth) const {
    if (!move.is_capture()) {
        return false;
    }
    if (qs_depth < qs_see_prune_min_depth_) {
        return false;
    }
    const int sv = see_capture(pos, move);
    if (qs_depth >= 5) {
        return sv < 0;
    }
    if (qs_depth == 4) {
        return sv < -80;
    }
    if (qs_depth == 3) {
        return sv < -220;
    }
    if (qs_depth == 2 && qs_see_prune_min_depth_ <= 2) {
        return sv < -350;
    }
    return false;
}

void Search::bump_seldepth(int v) {
    int old = seldepth_peak_.load(std::memory_order_relaxed);
    while (v > old && !seldepth_peak_.compare_exchange_weak(old, v, std::memory_order_relaxed)) {
    }
}

void Search::reset_seldepth() {
    seldepth_peak_.store(0, std::memory_order_relaxed);
}

void Search::resize_hash_mb(int megabytes) {
    if (megabytes < 1) {
        megabytes = 1;
    }
    if (megabytes > 65536) {
        megabytes = 65536;
    }
    std::unique_lock<std::shared_mutex> lk(tt_mutex);
    tt.clear();
    const size_t hint = static_cast<size_t>(megabytes) * 131072u;
    const size_t cap = static_cast<size_t>(1) << 28;
    tt.reserve(hint < cap ? hint : cap);
}

int Search::search(Position& pos, int depth) {
    reset_stats();
    reset_seldepth();
    return negamax(pos, depth, -INF, INF, 0, true, true);
}

Move Search::search_best_move(Position& pos, int depth) {
    reset_stats();
    return find_best_move(pos, depth);
}

uint64_t Search::get_hash(const Position& pos) const {
    return pos.zobrist_key();
}

bool Search::probe_tt(const Position& pos, int min_depth, TranspositionEntry* out) const {
    if (!out) {
        return false;
    }
    const uint64_t key = get_hash(pos);
    std::shared_lock<std::shared_mutex> lk(tt_mutex);
    const auto it = tt.find(key);
    if (it == tt.end() || it->second.depth < min_depth || it->second.key != key) {
        return false;
    }
    *out = it->second;
    return true;
}

void Search::store_hash(const Position& pos, int depth, int score, uint8_t flag, uint16_t best_mv) {
    const uint64_t key = get_hash(pos);
    std::unique_lock<std::shared_mutex> lk(tt_mutex);
    const auto it = tt.find(key);
    if (it != tt.end() && it->second.depth > depth) {
        return;
    }
    tt[key] = TranspositionEntry{key, depth, score, flag, best_mv};
}

void Search::update_killers(int ply, const Move& m) {
    if (m.is_capture()) {
        return;
    }
    if (ply < 0 || ply >= 128) {
        return;
    }
    if (killers_[ply][0].data == m.data) {
        return;
    }
    killers_[ply][1] = killers_[ply][0];
    killers_[ply][0] = m;
}

void Search::update_history(Color side, const Move& m, int bonus) {
    if (m.is_capture()) {
        return;
    }
    const int f = static_cast<int>(m.from());
    const int t = static_cast<int>(m.to());
    int& h = history_[side][f][t];
    h += bonus;
    if (h > 8192) {
        h = 8192;
    }
    if (h < -8192) {
        h = -8192;
    }
}

void Search::order_moves(const Position& pos, std::vector<Move>& moves, int ply, const Move* tt_hint) const {
    const Color us = pos.side_to_move();
    const int pi = std::min(std::max(ply, 0), 127);
    std::sort(moves.begin(), moves.end(), [&](const Move& a, const Move& b) {
        const auto score_of = [&](const Move& m) -> int64_t {
            int64_t s = 0;
            if (tt_hint && m.data == tt_hint->data) {
                s += (1LL << 40);
            }
            if (m.is_capture()) {
                s += (1LL << 36) + static_cast<int64_t>(see_capture(pos, m)) * 1024 + mvv_lva_key(pos, m);
            }
            if (m.data == killers_[pi][0].data) {
                s += 500000;
            } else if (m.data == killers_[pi][1].data) {
                s += 400000;
            }
            s += history_[us][static_cast<int>(m.from())][static_cast<int>(m.to())];
            return s;
        };
        return score_of(a) > score_of(b);
    });
}

int Search::negamax(Position& pos, int depth, int alpha, int beta, int ply, bool can_null, bool allow_iid) {
    const int64_t n = node_count.fetch_add(1, std::memory_order_relaxed) + 1;
    if (max_nodes_ >= 0 && n >= max_nodes_) {
        return alpha;
    }
    if (uci_stop_ && (n & 4095) == 0 && uci_stop_->load(std::memory_order_relaxed)) {
        return alpha;
    }

    const bool in_check = pos.is_check();
    bump_seldepth(ply + std::max(0, depth));

    if (depth <= 0 && !in_check) {
        return quiescence(pos, alpha, beta, 0, ply);
    }
    if (depth < -kCheckStackLimit) {
        return quiescence(pos, alpha, beta, 0, ply);
    }

    const int tt_depth = depth + (in_check ? 1 : 0);

    TranspositionEntry tte{};
    Move tt_move{};
    const bool tt_hit = probe_tt(pos, tt_depth, &tte);
    if (tt_hit) {
        tt_move = Move::from_packed(tte.best_mv);
        const int sc = mate_score_from_tt(tte.score, ply);
        if (tte.flag == kTtExact) {
            return sc;
        }
        if (tte.flag == kTtLower) {
            alpha = std::max(alpha, sc);
            if (alpha >= beta) {
                return alpha;
            }
        } else if (tte.flag == kTtUpper) {
            beta = std::min(beta, sc);
            if (alpha >= beta) {
                return beta;
            }
        }
    }

    if (allow_iid && depth >= 6 && !in_check && null_move_material_ok(pos) && (!tt_hit || tte.best_mv == 0)) {
        const int iid_d = std::max(1, depth - 3);
        (void)negamax(pos, iid_d, alpha, beta, ply, false, false);
        TranspositionEntry tte2{};
        if (probe_tt(pos, tt_depth, &tte2) && tte2.best_mv != 0) {
            tte.best_mv = tte2.best_mv;
            tt_move = Move::from_packed(tte.best_mv);
        }
    }

    if (can_null && depth >= 3 && !in_check && null_move_material_ok(pos)) {
        pos.null_move();
        int R = 3 + depth / 6;
        const int nd = depth - 1 - R;
        if (nd >= 1) {
            const int null_score = -negamax(pos, nd, -beta, -alpha, ply + 1, false, true);
            pos.unnul_move();
            if (null_score >= beta) {
                return beta;
            }
        } else {
            pos.unnul_move();
        }
    }

    std::vector<Move> legal_moves;
    pos.generate_legal_moves(legal_moves);

    if (legal_moves.empty()) {
        if (in_check) {
            return -MATE_SCORE + ply;
        }
        return 0;
    }

    const Move* tt_ptr = (tte.best_mv != 0) ? &tt_move : nullptr;
    order_moves(pos, legal_moves, ply, tt_ptr);

    const int static_eval = side_relative_eval(pos);
    const bool use_futility =
        !in_check && depth >= 1 && depth <= 3 && std::abs(static_eval) < 35000 && std::abs(alpha) < 35000 &&
        std::abs(beta) < 35000;

    const int orig_alpha = alpha;
    int best_score = -INF;
    Move best_move = legal_moves[0];
    uint16_t best_mv_pack = 0;

    const bool pvs_window = beta > alpha + 1;

    for (size_t mi = 0; mi < legal_moves.size(); ++mi) {
        const Move& move = legal_moves[mi];
        const Color us = pos.side_to_move();
        const int tr = Bitboards::rank(move.to());
        bool pawn_near_promo = false;
        if (pos.piece_on(move.from()) == PAWN) {
            if (us == WHITE && tr >= 5) {
                pawn_near_promo = true;
            }
            if (us == BLACK && tr <= 2) {
                pawn_near_promo = true;
            }
        }

        const bool is_tt_move = (tte.best_mv != 0 && move.data == tte.best_mv);
        const bool is_killer = is_killer_move(killers_, ply, move);

        if (use_futility && mi > 0 && !move.is_capture() && !is_tt_move && !is_killer) {
            const int h = history_[us][static_cast<int>(move.from())][static_cast<int>(move.to())];
            const int fut_scaled = kFutMargin[depth] * futility_margin_pct_ / 100;
            if (h <= futility_history_exempt_ && static_eval + fut_scaled <= alpha) {
                continue;
            }
        }

        pos.make_move(move);

        const bool child_in_check = pos.is_check();
        int next_depth = depth - 1;
        if (child_in_check) {
            next_depth += 1;
        }

        int score = 0;
        const bool try_lmr = mi > 0 && next_depth >= 3 && !move.is_capture() &&
                             !is_killer && !child_in_check && !pawn_near_promo && !is_tt_move;

        if (mi == 0 || !pvs_window) {
            score = -negamax(pos, next_depth, -beta, -alpha, ply + 1, true, true);
        } else if (try_lmr) {
            int R = 1 + static_cast<int>(mi) / 8;
            if (R > next_depth - 1) {
                R = next_depth - 1;
            }
            const int red_depth = next_depth - R;
            score = -negamax(pos, red_depth, -alpha - 1, -alpha, ply + 1, true, true);
            if (score > alpha) {
                score = -negamax(pos, next_depth, -alpha - 1, -alpha, ply + 1, true, true);
                if (score > alpha) {
                    score = -negamax(pos, next_depth, -beta, -alpha, ply + 1, true, true);
                }
            }
        } else {
            score = -negamax(pos, next_depth, -alpha - 1, -alpha, ply + 1, true, true);
            if (score > alpha) {
                score = -negamax(pos, next_depth, -beta, -alpha, ply + 1, true, true);
            }
        }

        pos.unmake_move(move);

        if (score > best_score) {
            best_score = score;
            best_move = move;
            best_mv_pack = move.data;
        }
        alpha = std::max(alpha, score);
        if (alpha >= beta) {
            update_killers(ply, move);
            update_history(us, move, depth * depth);
            break;
        }
    }

    const int orig_beta = beta;
    uint8_t flag = kTtExact;
    if (best_score <= orig_alpha) {
        flag = kTtUpper;
    } else if (best_score >= orig_beta) {
        flag = kTtLower;
    }
    store_hash(pos, tt_depth, mate_score_to_tt(best_score, ply), flag, best_mv_pack);

    return best_score;
}

int Search::quiescence(Position& pos, int alpha, int beta, int qs_depth, int base_ply) {
    const int64_t n = node_count.fetch_add(1, std::memory_order_relaxed) + 1;
    if (max_nodes_ >= 0 && n >= max_nodes_) {
        return alpha;
    }
    if (uci_stop_ && (n & 4095) == 0 && uci_stop_->load(std::memory_order_relaxed)) {
        return alpha;
    }

    bump_seldepth(base_ply + qs_depth);

    const int stand_pat = side_relative_eval(pos);

    if (stand_pat >= beta) {
        return beta;
    }

    if (alpha < stand_pat) {
        alpha = stand_pat;
    }

    if (qs_depth >= MAX_QUIESCENCE_DEPTH) {
        return alpha;
    }

    std::vector<Move> moves;
    pos.generate_pseudo_legal_moves(moves);
    sort_quiescence_captures(pos, moves);

    for (const auto& move : moves) {
        if (!move.is_capture()) {
            continue;
        }
        if (qs_prune_capture_see(pos, move, qs_depth)) {
            continue;
        }

        pos.make_move(move);
        bool legal = !pos.is_in_check(static_cast<Color>(1 - pos.side_to_move()));

        if (legal) {
            int score = -quiescence(pos, -beta, -alpha, qs_depth + 1, base_ply);
            pos.unmake_move(move);

            if (score >= beta) {
                return beta;
            }

            if (score > alpha) {
                alpha = score;
            }
        } else {
            pos.unmake_move(move);
        }
    }

    return alpha;
}

static bool same_from_to(const Move& a, const Move& b) {
    return a.from() == b.from() && a.to() == b.to();
}

std::pair<Move, int> Search::root_search(Position& pos, int depth) {
    return root_search(pos, depth, nullptr, nullptr, 1, -INF, INF, nullptr);
}

std::pair<Move, int> Search::root_search(Position& pos, int depth, const std::vector<Move>* restrict_moves,
                                         std::vector<std::pair<Move, int>>* multipv_out, int multipv_count,
                                         int root_alpha, int root_beta, const Move* prev_iteration_best) {
    reset_seldepth();

    std::vector<Move> legal_moves;
    pos.generate_legal_moves(legal_moves);

    if (legal_moves.empty()) {
        return {Move(), 0};
    }

    std::vector<Move> moves;
    if (restrict_moves && !restrict_moves->empty()) {
        for (const Move& m : legal_moves) {
            for (const Move& r : *restrict_moves) {
                if (same_from_to(m, r)) {
                    moves.push_back(m);
                    break;
                }
            }
        }
        if (moves.empty()) {
            moves = legal_moves;
        }
    } else {
        moves = legal_moves;
    }

    if (prev_iteration_best && prev_iteration_best->data != 0 && multipv_count == 1) {
        auto it = std::find_if(moves.begin(), moves.end(), [&](const Move& m) {
            return m.data == prev_iteration_best->data;
        });
        if (it != moves.end() && it != moves.begin()) {
            const Move pv = *it;
            moves.erase(it);
            moves.insert(moves.begin(), pv);
        }
    }

    const int ra = (multipv_count > 1) ? -INF : root_alpha;
    const int rb = (multipv_count > 1) ? INF : root_beta;

    order_moves(pos, moves, 0, nullptr);

    std::vector<std::pair<Move, int>> ranked;
    ranked.reserve(moves.size());

    const bool use_parallel =
        thread_count_ > 1 && static_cast<int>(moves.size()) >= 2 && depth >= 1;

    if (use_parallel) {
        const int nw = std::min(thread_count_, static_cast<int>(moves.size()));
        std::mutex ranked_mutex;
        const Position base = pos;
        std::vector<std::thread> workers;
        workers.reserve(static_cast<size_t>(nw));

        for (int t = 0; t < nw; ++t) {
            workers.emplace_back([this, t, nw, base, depth, ra, rb, &moves, &ranked, &ranked_mutex]() {
                for (size_t j = static_cast<size_t>(t); j < moves.size(); j += static_cast<size_t>(nw)) {
                    if (uci_stop_ && uci_stop_->load(std::memory_order_relaxed)) {
                        break;
                    }
                    Position p = base;
                    const Move move = moves[j];
                    p.make_move(move);
                    const int score = -negamax(p, depth - 1, -rb, -ra, 1, true, true);
                    std::lock_guard<std::mutex> lk(ranked_mutex);
                    ranked.push_back({move, score});
                }
            });
        }
        for (auto& w : workers) {
            w.join();
        }
    } else {
        for (const auto& move : moves) {
            if (uci_stop_ && uci_stop_->load(std::memory_order_relaxed)) {
                break;
            }
            pos.make_move(move);
            int score = -negamax(pos, depth - 1, -rb, -ra, 1, true, true);
            pos.unmake_move(move);
            ranked.push_back({move, score});
        }
    }

    if (ranked.empty()) {
        return {moves[0], 0};
    }

    std::sort(ranked.begin(), ranked.end(),
              [](const std::pair<Move, int>& a, const std::pair<Move, int>& b) { return a.second > b.second; });

    if (multipv_out != nullptr && multipv_count > 0) {
        multipv_out->clear();
        const int n = std::min(multipv_count, static_cast<int>(ranked.size()));
        for (int i = 0; i < n; ++i) {
            multipv_out->push_back(ranked[static_cast<size_t>(i)]);
        }
    }

    return ranked[0];
}

Move Search::find_best_move(Position& pos, int depth) {
    return root_search(pos, depth).first;
}

void Search::clear_tt() {
    std::unique_lock<std::shared_mutex> lk(tt_mutex);
    tt.clear();
}

int Search::hashfull_permille() const {
    std::shared_lock<std::shared_mutex> lk(tt_mutex);
    const size_t buckets = tt.bucket_count();
    if (buckets == 0 || tt.empty()) {
        return 0;
    }
    const size_t raw = tt.size() * 1000 / buckets;
    return static_cast<int>(std::min<size_t>(1000, raw));
}
