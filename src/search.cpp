#include "search.h"
#include "evaluation.h"
#include <algorithm>
#include <array>
#include <climits>
#include <cmath>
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

// All pieces (either color) that attack `s` given occupancy `occ`.
Bitboard attackers_to(const Position& pos, Square s, Bitboard occ) {
    return (Bitboards::pawn_attacks(s, WHITE) & pos.pieces(BLACK, PAWN)) |
           (Bitboards::pawn_attacks(s, BLACK) & pos.pieces(WHITE, PAWN)) |
           (Bitboards::knight_attacks(s) & pos.pieces(KNIGHT)) |
           (Bitboards::king_attacks(s) & pos.pieces(KING)) |
           (Bitboards::bishop_attacks(s, occ) & (pos.pieces(BISHOP) | pos.pieces(QUEEN))) |
           (Bitboards::rook_attacks(s, occ) & (pos.pieces(ROOK) | pos.pieces(QUEEN)));
}

// Static Exchange Evaluation of a capture using the classic bitboard swap-off
// algorithm with x-ray handling. Returns material gain in centipawns for the
// side to move (positive = favorable).
int see_capture(const Position& pos, const Move& m) {
    if (!m.is_capture()) {
        return 0;
    }
    const Square from = m.from();
    const Square to = m.to();
    const Color us = pos.side_to_move();

    Bitboard occ = pos.occupied();
    const Bitboard bishops_queens = pos.pieces(BISHOP) | pos.pieces(QUEEN);
    const Bitboard rooks_queens = pos.pieces(ROOK) | pos.pieces(QUEEN);

    // Initial victim value (en passant captures a pawn not on `to`).
    int victim_val;
    if (m.is_en_passant()) {
        victim_val = kPieceVal[PAWN];
        const Square cap_sq = (us == WHITE) ? static_cast<Square>(to - 8)
                                            : static_cast<Square>(to + 8);
        occ &= ~Bitboards::square_bb(cap_sq);
    } else {
        const int vpt = pos.piece_on(to);
        if (vpt < 0 || vpt > 5) return 0;
        victim_val = kPieceVal[vpt];
    }

    int gain[32];
    int d = 0;
    gain[0] = victim_val;

    int attacker_val = kPieceVal[pos.piece_on(from)];
    occ &= ~Bitboards::square_bb(from);

    Bitboard attackers = attackers_to(pos, to, occ) & occ;
    Color side = static_cast<Color>(1 - us);

    while (true) {
        // Least valuable attacker of `side`.
        Bitboard side_attackers = attackers & pos.pieces(side);
        if (!side_attackers) break;

        PieceType lva = PAWN;
        Bitboard from_bb = 0;
        for (int pt = PAWN; pt <= KING; ++pt) {
            const Bitboard b = side_attackers & pos.pieces(static_cast<PieceType>(pt));
            if (b) {
                lva = static_cast<PieceType>(pt);
                from_bb = b & (~b + 1);  // isolate one
                break;
            }
        }

        // A king may not capture into a square the opponent still defends.
        if (lva == KING && (attackers & pos.pieces(static_cast<Color>(1 - side)))) {
            break;
        }

        ++d;
        gain[d] = attacker_val - gain[d - 1];
        attacker_val = kPieceVal[lva];
        occ ^= from_bb;

        // X-ray: re-expose sliders behind the removed attacker.
        if (lva == PAWN || lva == BISHOP || lva == QUEEN) {
            attackers |= Bitboards::bishop_attacks(to, occ) & bishops_queens;
        }
        if (lva == ROOK || lva == QUEEN) {
            attackers |= Bitboards::rook_attacks(to, occ) & rooks_queens;
        }
        attackers &= occ;
        side = static_cast<Color>(1 - side);

        if (d >= 31) break;
    }

    // Negamax the gain stack back to the root.
    while (d > 0) {
        gain[d - 1] = -std::max(-gain[d - 1], gain[d]);
        --d;
    }
    return gain[0];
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
    resize_hash_mb(16);
    init_reductions();
}

void Search::init_reductions() {
    // Log-based late-move-reduction table (depth x move-number).
    for (int d = 0; d < 64; ++d) {
        for (int m = 0; m < 64; ++m) {
            if (d == 0 || m == 0) {
                lmr_[d][m] = 0;
            } else {
                lmr_[d][m] = static_cast<int>(0.75 + std::log(d) * std::log(m) / 2.25);
            }
        }
    }
}

void Search::reset_stats() {
    node_count.store(0, std::memory_order_relaxed);
    ++tt_gen_;  // age the transposition table for this search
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

int Search::see_value(const Position& pos, const Move& m) const {
    return see_capture(pos, m);
}

std::vector<Move> Search::extract_pv(Position pos, int max_len) const {
    std::vector<Move> pv;
    std::vector<uint64_t> seen;
    for (int i = 0; i < max_len; ++i) {
        TranspositionEntry tte{};
        if (!probe_tt(pos, -1000000, &tte) || tte.best_mv == 0) {
            break;
        }
        const Move m = Move::from_packed(tte.best_mv);
        std::vector<Move> legal;
        pos.generate_legal_moves(legal);
        bool ok = false;
        for (const Move& x : legal) {
            if (x.data == m.data) { ok = true; break; }
        }
        if (!ok) {
            break;
        }
        const uint64_t key = pos.zobrist_key();
        bool cycle = false;
        for (uint64_t k : seen) {
            if (k == key) { cycle = true; break; }
        }
        if (cycle) {
            break;
        }
        seen.push_back(key);
        pv.push_back(m);
        pos.make_move(m);
    }
    return pv;
}

void Search::set_uci_limits(std::atomic<bool>* stop_flag, int64_t max_nodes) {
    uci_stop_ = stop_flag;
    max_nodes_ = max_nodes;
}

void Search::clear_uci_limits() {
    uci_stop_ = nullptr;
    max_nodes_ = -1;
}

void Search::set_deadline_ms(int64_t ms_from_now) {
    if (ms_from_now <= 0) {
        has_deadline_ = false;
        return;
    }
    has_deadline_ = true;
    deadline_ = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms_from_now);
}

void Search::clear_deadline() {
    has_deadline_ = false;
}

void Search::clear_heuristics() {
    std::memset(killers_, 0, sizeof(killers_));
    std::memset(history_, 0, sizeof(history_));
    std::memset(counter_, 0, sizeof(counter_));
    std::memset(last_made_, 0, sizeof(last_made_));
    std::memset(capture_history_, 0, sizeof(capture_history_));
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
    const size_t bytes = static_cast<size_t>(megabytes) * 1024u * 1024u;
    size_t entries = bytes / sizeof(TTSlot);
    // Round down to a power of two so we can index with a mask.
    size_t pow2 = 1;
    while (pow2 * 2 <= entries) {
        pow2 *= 2;
    }
    if (pow2 < 1024) {
        pow2 = 1024;
    }
    tt_.assign(pow2, TTSlot{});
    tt_mask_ = pow2 - 1;
}

namespace {
// Pack a logical TT record into a single 64-bit data word.
//   bits  0-21  best move
//   bits 22-29  depth + 64 (bias for shallow negative search depths)
//   bits 30-31  bound flag
//   bits 32-39  generation
//   bits 40-57  score + 131072 (bias)
inline uint64_t tt_pack(int score, int depth, uint8_t flag, uint8_t gen, uint32_t mv) {
    uint64_t d = static_cast<uint64_t>(mv & 0x3FFFFFu);
    d |= static_cast<uint64_t>((depth + 64) & 0xFF) << 22;
    d |= static_cast<uint64_t>(flag & 0x3) << 30;
    d |= static_cast<uint64_t>(gen) << 32;
    d |= static_cast<uint64_t>((score + 131072) & 0x3FFFF) << 40;
    return d;
}
inline void tt_unpack(uint64_t d, TranspositionEntry& e) {
    e.best_mv = static_cast<uint32_t>(d & 0x3FFFFFu);
    e.depth = static_cast<int16_t>(static_cast<int>((d >> 22) & 0xFF) - 64);
    e.flag = static_cast<uint8_t>((d >> 30) & 0x3);
    e.gen = static_cast<uint8_t>((d >> 32) & 0xFF);
    e.score = static_cast<int32_t>((d >> 40) & 0x3FFFF) - 131072;
}
}  // namespace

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
    if (!out || tt_.empty()) {
        return false;
    }
    const uint64_t key = get_hash(pos);
    const TTSlot& slot = tt_[key & tt_mask_];
    const uint64_t data = slot.data;
    // Lockless validation: reject torn / empty / mismatched entries.
    if ((slot.key ^ data) != key) {
        return false;
    }
    TranspositionEntry e;
    e.key = key;
    tt_unpack(data, e);
    if (e.depth < min_depth) {
        return false;
    }
    *out = e;
    return true;
}

void Search::store_hash(const Position& pos, int depth, int score, uint8_t flag, uint32_t best_mv) {
    if (tt_.empty()) {
        return;
    }
    const uint64_t key = get_hash(pos);
    TTSlot& slot = tt_[key & tt_mask_];
    const uint64_t cur_data = slot.data;
    const bool same_pos = ((slot.key ^ cur_data) == key);

    TranspositionEntry cur{};
    if (same_pos) {
        tt_unpack(cur_data, cur);
    }
    const bool occupied = (slot.key != 0 || slot.data != 0);

    // Depth-preferred replacement with aging.
    const bool replace = !occupied || (same_pos) || (cur.gen != tt_gen_) ||
                         (static_cast<int>(cur.depth) <= depth);
    if (!replace) {
        return;
    }
    // Preserve a known best move if the new entry lacks one for the same slot.
    uint32_t mv = best_mv;
    if (mv == 0 && same_pos) {
        mv = cur.best_mv;
    }
    const uint64_t data = tt_pack(score, depth, flag, tt_gen_, mv);
    slot.data = data;
    slot.key = key ^ data;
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

void Search::update_capture_history(const Position& pos, const Move& m, int bonus) {
    if (!m.is_capture()) {
        return;
    }
    const int att = static_cast<int>(m.piece());
    const int to = static_cast<int>(m.to());
    int vic = m.is_en_passant() ? PAWN : pos.piece_on(m.to());
    if (vic < 0 || vic > 5 || att < 0 || att > 5) {
        return;
    }
    int& h = capture_history_[att][to][vic];
    h += bonus;
    if (h > 8192) h = 8192;
    if (h < -8192) h = -8192;
}

void Search::order_moves(const Position& pos, std::vector<Move>& moves, int ply, const Move* tt_hint,
                         const Move* counter) const {
    const Color us = pos.side_to_move();
    const int pi = std::min(std::max(ply, 0), 127);
    std::sort(moves.begin(), moves.end(), [&](const Move& a, const Move& b) {
        const auto score_of = [&](const Move& m) -> int64_t {
            int64_t s = 0;
            if (tt_hint && m.data == tt_hint->data) {
                s += (1LL << 40);
            }
            if (m.is_capture()) {
                const int att = static_cast<int>(m.piece());
                const int vic = m.is_en_passant() ? PAWN : pos.piece_on(m.to());
                const int ch = (vic >= 0 && vic <= 5) ? capture_history_[att][m.to()][vic] : 0;
                s += (1LL << 36) + static_cast<int64_t>(see_capture(pos, m)) * 1024 +
                     mvv_lva_key(pos, m) + ch;
            }
            if (m.is_promotion()) {
                s += (1LL << 35) + static_cast<int64_t>(m.promotion()) * 1000;
            }
            if (m.data == killers_[pi][0].data) {
                s += 500000;
            } else if (m.data == killers_[pi][1].data) {
                s += 400000;
            }
            if (counter && m.data == counter->data) {
                s += 250000;
            }
            s += history_[us][static_cast<int>(m.from())][static_cast<int>(m.to())];
            return s;
        };
        return score_of(a) > score_of(b);
    });
}

int Search::negamax(Position& pos, int depth, int alpha, int beta, int ply, bool can_null, bool allow_iid) {
    const int64_t n = node_count.fetch_add(1, std::memory_order_relaxed) + 1;
    if (out_of_time(n)) {
        return alpha;
    }

    const bool in_check = pos.is_check();
    bump_seldepth(ply + std::max(0, depth));

    // Draw detection: fifty-move rule, repetition (a single recurrence inside
    // the tree is scored as a draw), and insufficient material.
    if (ply > 0 && (pos.halfmove_clock() >= 100 || pos.is_repetition(2) ||
                    pos.is_insufficient_material())) {
        return 0;
    }

    // Mate-distance pruning: never look for a mate longer than one already
    // guaranteed by the bounds.
    if (ply > 0) {
        alpha = std::max(alpha, -MATE_SCORE + ply);
        beta = std::min(beta, MATE_SCORE - ply - 1);
        if (alpha >= beta) {
            return alpha;
        }
    }

    if (depth <= 0 && !in_check) {
        return quiescence(pos, alpha, beta, 0, ply);
    }
    if (depth < -kCheckStackLimit) {
        return quiescence(pos, alpha, beta, 0, ply);
    }

    const int tt_depth = depth + (in_check ? 1 : 0);
    const uint32_t excluded = (ply >= 0 && ply < 256) ? excluded_[ply] : 0u;

    TranspositionEntry tte{};
    Move tt_move{};
    int tt_score = 0;
    const bool tt_hit = probe_tt(pos, tt_depth, &tte);
    if (tt_hit) {
        tt_move = Move::from_packed(tte.best_mv);
        tt_score = mate_score_from_tt(tte.score, ply);
        // Skip TT cutoffs during a singular search (excluded move set).
        if (excluded == 0) {
            const int sc = tt_score;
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
    }

    const bool pv_node = beta - alpha > 1;
    const int static_eval = in_check ? -INF : side_relative_eval(pos);
    if (!in_check) {
        eval_stack_[std::min(ply, 255)] = static_eval;
    }
    const bool improving =
        !in_check && ply >= 2 && static_eval > eval_stack_[std::min(ply - 2, 255)];

    // Reverse futility pruning (static null move): if the static eval is far
    // above beta, assume a quiet move holds it and prune.
    if (!in_check && !pv_node && excluded == 0 && depth <= 6 && std::abs(beta) < 40000 &&
        static_eval - 85 * depth + (improving ? 0 : 30) >= beta) {
        return static_eval;
    }

    // Razoring: at shallow depth with a hopeless static eval, fall back to a
    // quiescence check before spending a full-width search.
    if (!in_check && !pv_node && excluded == 0 && depth <= 3 && std::abs(alpha) < 40000 &&
        static_eval + 240 * depth < alpha) {
        const int q = quiescence(pos, alpha, beta, 0, ply);
        if (q < alpha) {
            return q;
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

    if (can_null && excluded == 0 && depth >= 3 && !in_check && static_eval >= beta &&
        null_move_material_ok(pos)) {
        pos.null_move();
        int R = 3 + depth / 6 + std::min(3, (static_eval - beta) / 200);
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
    const Move prev = (ply > 0 && ply < 256) ? last_made_[ply] : Move();
    const Move cm = counter_[prev.from()][prev.to()];
    const Move* counter_ptr = (prev.data != 0 && cm.data != 0) ? &cm : nullptr;
    order_moves(pos, legal_moves, ply, tt_ptr, counter_ptr);

    // ProbCut: at non-PV nodes, a capture that beats a raised beta even at
    // shallow depth is very likely a real beta cutoff.
    if (!in_check && !pv_node && excluded == 0 && depth >= 5 && std::abs(beta) < 40000) {
        const int rbeta = beta + 180;
        for (const Move& move : legal_moves) {
            if (!move.is_capture()) {
                continue;
            }
            if (see_capture(pos, move) < rbeta - static_eval) {
                continue;
            }
            if (ply + 1 < 256) {
                last_made_[ply + 1] = move;
            }
            pos.make_move(move);
            int score = -quiescence(pos, -rbeta, -rbeta + 1, 0, ply + 1);
            if (score >= rbeta) {
                score = -negamax(pos, depth - 4, -rbeta, -rbeta + 1, ply + 1, true, true);
            }
            pos.unmake_move(move);
            if (score >= rbeta) {
                return score;
            }
        }
    }

    const bool use_futility =
        !in_check && depth >= 1 && depth <= 3 && std::abs(static_eval) < 35000 && std::abs(alpha) < 35000 &&
        std::abs(beta) < 35000;

    // Late-move-pruning quiet-move caps by depth (looser when improving).
    auto lmp_limit = [&](int d) { return (improving ? 5 + d * d : 3 + d * d / 2); };

    const int orig_alpha = alpha;
    int best_score = -INF;
    Move best_move = legal_moves[0];
    uint32_t best_mv_pack = 0;
    const Color us = pos.side_to_move();

    const bool pvs_window = beta > alpha + 1;
    int quiet_count = 0;

    for (size_t mi = 0; mi < legal_moves.size(); ++mi) {
        const Move& move = legal_moves[mi];
        if (move.data == excluded) {
            continue;  // skip the move being tested for singularity
        }
        const bool is_capture = move.is_capture();
        const bool is_quiet = !is_capture && !move.is_promotion();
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
        const int hist = history_[us][static_cast<int>(move.from())][static_cast<int>(move.to())];

        // Move-based pruning for quiet moves (skip the first/important moves).
        // Never forward-prune at PV nodes — those are the critical lines.
        if (mi > 0 && is_quiet && !is_tt_move && !is_killer && !in_check && !pv_node &&
            !pawn_near_promo && best_score > -40000) {
            // Late move pruning by move count.
            if (depth <= 6 && quiet_count >= lmp_limit(depth)) {
                ++quiet_count;
                continue;
            }
            // History-aware futility pruning at shallow depth.
            if (use_futility) {
                const int fut_scaled = kFutMargin[depth] * futility_margin_pct_ / 100;
                if (hist <= futility_history_exempt_ && static_eval + fut_scaled <= alpha) {
                    ++quiet_count;
                    continue;
                }
            }
        }

        // SEE pruning of clearly losing captures at shallow depth (non-PV only).
        if (mi > 0 && is_capture && !is_tt_move && !in_check && !pv_node && depth <= 6 &&
            best_score > -40000 && see_capture(pos, move) < -20 * depth * depth) {
            continue;
        }

        // Singular extension: if the TT move is much better than every
        // alternative (a reduced search of the others fails below a margin), it
        // is "singular" and worth searching one ply deeper.
        int extension = 0;
        if (excluded == 0 && is_tt_move && ply > 0 && depth >= 8 && !in_check &&
            tte.depth >= depth - 3 && (tte.flag == kTtLower || tte.flag == kTtExact) &&
            std::abs(tt_score) < 40000) {
            const int sbeta = tt_score - 2 * depth;
            excluded_[ply] = move.data;
            const int v = negamax(pos, (depth - 1) / 2, sbeta - 1, sbeta, ply, false, false);
            excluded_[ply] = 0;
            if (v < sbeta) {
                extension = 1;
            }
        }

        if (ply + 1 < 256) {
            last_made_[ply + 1] = move;
        }
        pos.make_move(move);

        const bool child_in_check = pos.is_check();
        int next_depth = depth - 1 + extension;
        if (child_in_check) {
            next_depth += 1;  // check extension
        }

        if (is_quiet) {
            ++quiet_count;
        }

        int score = 0;
        const bool try_lmr = mi >= 2 && depth >= 3 && is_quiet && !is_killer &&
                             !child_in_check && !pawn_near_promo && !is_tt_move;

        if (mi == 0 || !pvs_window) {
            score = -negamax(pos, next_depth, -beta, -alpha, ply + 1, true, true);
        } else if (try_lmr) {
            int R = lmr_[std::min(depth, 63)][std::min(static_cast<int>(mi), 63)];
            if (!improving) R += 1;
            if (pv_node) R -= 1;
            R -= hist / 4096;  // reduce good-history moves less
            if (R < 0) R = 0;
            if (R > next_depth - 1) R = next_depth - 1;
            const int red_depth = next_depth - R;
            score = -negamax(pos, red_depth, -alpha - 1, -alpha, ply + 1, true, true);
            if (score > alpha) {
                score = -negamax(pos, next_depth, -alpha - 1, -alpha, ply + 1, true, true);
                if (score > alpha && score < beta) {
                    score = -negamax(pos, next_depth, -beta, -alpha, ply + 1, true, true);
                }
            }
        } else {
            score = -negamax(pos, next_depth, -alpha - 1, -alpha, ply + 1, true, true);
            if (score > alpha && score < beta) {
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
            if (is_quiet) {
                update_killers(ply, move);
                update_history(us, move, depth * depth);
                if (prev.data != 0) {
                    counter_[prev.from()][prev.to()] = move;
                }
            } else if (is_capture) {
                update_capture_history(pos, move, depth * depth);
            }
            break;
        }
    }

    // A singular search excludes a move, so its result must not pollute the TT.
    if (excluded == 0) {
        const int orig_beta = beta;
        uint8_t flag = kTtExact;
        if (best_score <= orig_alpha) {
            flag = kTtUpper;
        } else if (best_score >= orig_beta) {
            flag = kTtLower;
        }
        store_hash(pos, tt_depth, mate_score_to_tt(best_score, ply), flag, best_mv_pack);
    }

    return best_score;
}

int Search::quiescence(Position& pos, int alpha, int beta, int qs_depth, int base_ply) {
    const int64_t n = node_count.fetch_add(1, std::memory_order_relaxed) + 1;
    if (out_of_time(n)) {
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
        // Search captures and queen promotions; quiet moves are skipped in
        // quiescence (a queen promotion is a large tactical swing worth seeing).
        const bool is_queen_promo = move.is_promotion() && move.promotion() == QUEEN;
        if (!move.is_capture() && !is_queen_promo) {
            continue;
        }
        if (move.is_capture() && qs_prune_capture_see(pos, move, qs_depth)) {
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

    order_moves(pos, moves, 0, nullptr, nullptr);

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
    std::fill(tt_.begin(), tt_.end(), TTSlot{});
}

int Search::hashfull_permille() const {
    if (tt_.empty()) {
        return 0;
    }
    const size_t sample = std::min<size_t>(1000, tt_.size());
    size_t used = 0;
    for (size_t i = 0; i < sample; ++i) {
        const uint64_t data = tt_[i].data;
        if ((tt_[i].key != 0 || data != 0) &&
            static_cast<uint8_t>((data >> 32) & 0xFF) == tt_gen_) {
            ++used;
        }
    }
    return static_cast<int>(used * 1000 / sample);
}
