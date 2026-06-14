#include "evaluation.h"
#include <algorithm>

namespace {

// ---- Piece-square tables (indexed a1..h8; mirrored for Black) ----

constexpr int pawn_table[64] = {
    0,  0,  0,  0,  0,  0,  0,  0,
    5, 10, 10,-20,-20, 10, 10,  5,
    5, -5,-10,  0,  0,-10, -5,  5,
    0,  0,  0, 20, 20,  0,  0,  0,
    5,  5, 10, 25, 25, 10,  5,  5,
    10, 10, 20, 30, 30, 20, 10, 10,
    50, 50, 50, 50, 50, 50, 50, 50,
    0,  0,  0,  0,  0,  0,  0,  0
};
constexpr int knight_table[64] = {
    -50,-40,-30,-30,-30,-30,-40,-50,
    -40,-20,  0,  0,  0,  0,-20,-40,
    -30,  0, 10, 15, 15, 10,  0,-30,
    -30,  5, 15, 20, 20, 15,  5,-30,
    -30,  0, 15, 20, 20, 15,  0,-30,
    -30,  5, 10, 15, 15, 10,  5,-30,
    -40,-20,  0,  5,  5,  0,-20,-40,
    -50,-40,-30,-30,-30,-30,-40,-50
};
constexpr int bishop_table[64] = {
    -20,-10,-10,-10,-10,-10,-10,-20,
    -10,  0,  0,  0,  0,  0,  0,-10,
    -10,  0,  5, 10, 10,  5,  0,-10,
    -10,  5,  5, 10, 10,  5,  5,-10,
    -10,  0, 10, 10, 10, 10,  0,-10,
    -10, 10, 10, 10, 10, 10, 10,-10,
    -10,  5,  0,  0,  0,  0,  5,-10,
    -20,-10,-10,-10,-10,-10,-10,-20
};
constexpr int rook_table[64] = {
    0,  0,  0,  0,  0,  0,  0,  0,
    5, 10, 10, 10, 10, 10, 10,  5,
    -5,  0,  0,  0,  0,  0,  0, -5,
    -5,  0,  0,  0,  0,  0,  0, -5,
    -5,  0,  0,  0,  0,  0,  0, -5,
    -5,  0,  0,  0,  0,  0,  0, -5,
    -5,  0,  0,  0,  0,  0,  0, -5,
    0,  0,  0,  5,  5,  0,  0,  0
};
constexpr int queen_table[64] = {
    -20,-10,-10, -5, -5,-10,-10,-20,
    -10,  0,  0,  0,  0,  0,  0,-10,
    -10,  0,  5,  5,  5,  5,  0,-10,
    -5,  0,  5,  5,  5,  5,  0, -5,
    0,  0,  5,  5,  5,  5,  0, -5,
    -10,  5,  5,  5,  5,  5,  0,-10,
    -10,  0,  5,  0,  0,  0,  0,-10,
    -20,-10,-10, -5, -5,-10,-10,-20
};
// King midgame: stay tucked behind pawns.
constexpr int king_mg_table[64] = {
    -30,-40,-40,-50,-50,-40,-40,-30,
    -30,-40,-40,-50,-50,-40,-40,-30,
    -30,-40,-40,-50,-50,-40,-40,-30,
    -30,-40,-40,-50,-50,-40,-40,-30,
    -20,-30,-30,-40,-40,-30,-30,-20,
    -10,-20,-20,-20,-20,-20,-20,-10,
    20, 30, 10,  0,  0, 10, 30, 20,
    20, 30, 30,  0,  0, 30, 30, 20
};
// King endgame: centralize.
constexpr int king_eg_table[64] = {
    -50,-30,-30,-30,-30,-30,-30,-50,
    -30,-10,  0,  0,  0,  0,-10,-30,
    -30,  0, 20, 30, 30, 20,  0,-30,
    -30,  0, 30, 40, 40, 30,  0,-30,
    -30,  0, 30, 40, 40, 30,  0,-30,
    -30,  0, 20, 30, 30, 20,  0,-30,
    -30,-10,  0,  0,  0,  0,-10,-30,
    -50,-30,-30,-30,-30,-30,-30,-50
};

constexpr Bitboard file_bb(int f) { return FILE_A << f; }

constexpr int kPhaseKnight = 1, kPhaseBishop = 1, kPhaseRook = 2, kPhaseQueen = 4;
constexpr int kPhaseMax = 24;

constexpr int kPassedMg[8] = {0, 5, 10, 20, 35, 60, 100, 0};
constexpr int kPassedEg[8] = {0, 10, 20, 35, 60, 100, 150, 0};

int game_phase(const Position& pos) {
    int phase = Bitboards::popcount(pos.pieces(KNIGHT)) * kPhaseKnight +
                Bitboards::popcount(pos.pieces(BISHOP)) * kPhaseBishop +
                Bitboards::popcount(pos.pieces(ROOK)) * kPhaseRook +
                Bitboards::popcount(pos.pieces(QUEEN)) * kPhaseQueen;
    return phase > kPhaseMax ? kPhaseMax : phase;
}

int mobility_score(const Position& pos, Color c) {
    const Bitboard occ = pos.occupied();
    const Bitboard my = pos.pieces(c);
    const Bitboard not_mine = ~my;
    int s = 0;
    Bitboard kn = pos.pieces(c, KNIGHT);
    while (kn) {
        const Square sq = static_cast<Square>(Bitboards::lsb(kn));
        Bitboards::pop_lsb(kn);
        s += 2 * Bitboards::popcount(Bitboards::knight_attacks(sq) & not_mine);
    }
    Bitboard bi = pos.pieces(c, BISHOP);
    while (bi) {
        const Square sq = static_cast<Square>(Bitboards::lsb(bi));
        Bitboards::pop_lsb(bi);
        s += Bitboards::popcount(Bitboards::bishop_attacks(sq, occ) & not_mine);
    }
    Bitboard rk = pos.pieces(c, ROOK);
    while (rk) {
        const Square sq = static_cast<Square>(Bitboards::lsb(rk));
        Bitboards::pop_lsb(rk);
        s += Bitboards::popcount(Bitboards::rook_attacks(sq, occ) & not_mine);
    }
    Bitboard qu = pos.pieces(c, QUEEN);
    while (qu) {
        const Square sq = static_cast<Square>(Bitboards::lsb(qu));
        Bitboards::pop_lsb(qu);
        s += Bitboards::popcount(Bitboards::queen_attacks(sq, occ) & not_mine) / 2;
    }
    return s;
}

void pawn_structure(const Position& pos, Color c, int& mg, int& eg) {
    mg = 0;
    eg = 0;
    const Bitboard own = pos.pieces(c, PAWN);
    const Bitboard enemy = pos.pieces(static_cast<Color>(1 - c), PAWN);

    Bitboard pawns = own;
    while (pawns) {
        const Square s = static_cast<Square>(Bitboards::lsb(pawns));
        Bitboards::pop_lsb(pawns);
        const int f = Bitboards::file(s);
        const int r = Bitboards::rank(s);
        const int rel_rank = (c == WHITE) ? r : 7 - r;

        Bitboard front_files = file_bb(f);
        if (f > 0) front_files |= file_bb(f - 1);
        if (f < 7) front_files |= file_bb(f + 1);
        const Bitboard ahead = (c == WHITE) ? ~((1ULL << ((r + 1) * 8)) - 1)
                                            : ((1ULL << (r * 8)) - 1);
        if (!(enemy & front_files & ahead)) {
            mg += kPassedMg[rel_rank];
            eg += kPassedEg[rel_rank];
        }
        if (Bitboards::popcount(own & file_bb(f)) > 1) {
            mg -= 8;
            eg -= 12;
        }
        Bitboard adj = 0;
        if (f > 0) adj |= file_bb(f - 1);
        if (f < 7) adj |= file_bb(f + 1);
        if (!(own & adj)) {
            mg -= 12;
            eg -= 8;
        }
    }
}

// Danger that `attacker` poses to the defending king, as weighted attack units.
int king_attack_units(const Position& pos, Color attacker) {
    const Color defender = static_cast<Color>(1 - attacker);
    const Bitboard dk = pos.pieces(defender, KING);
    if (!dk) return 0;
    const Square ks = static_cast<Square>(Bitboards::lsb(dk));
    const Bitboard zone = Bitboards::king_attacks(ks) | Bitboards::square_bb(ks);
    const Bitboard occ = pos.occupied();
    int units = 0;

    Bitboard kn = pos.pieces(attacker, KNIGHT);
    while (kn) {
        const Square s = static_cast<Square>(Bitboards::lsb(kn));
        Bitboards::pop_lsb(kn);
        units += 2 * Bitboards::popcount(Bitboards::knight_attacks(s) & zone);
    }
    Bitboard bi = pos.pieces(attacker, BISHOP);
    while (bi) {
        const Square s = static_cast<Square>(Bitboards::lsb(bi));
        Bitboards::pop_lsb(bi);
        units += 2 * Bitboards::popcount(Bitboards::bishop_attacks(s, occ) & zone);
    }
    Bitboard rk = pos.pieces(attacker, ROOK);
    while (rk) {
        const Square s = static_cast<Square>(Bitboards::lsb(rk));
        Bitboards::pop_lsb(rk);
        units += 3 * Bitboards::popcount(Bitboards::rook_attacks(s, occ) & zone);
    }
    Bitboard qu = pos.pieces(attacker, QUEEN);
    while (qu) {
        const Square s = static_cast<Square>(Bitboards::lsb(qu));
        Bitboards::pop_lsb(qu);
        units += 5 * Bitboards::popcount(Bitboards::queen_attacks(s, occ) & zone);
    }
    return units;
}

// Pawn shelter in front of the king (middlegame term).
int pawn_shield(const Position& pos, Color c) {
    const Bitboard k = pos.pieces(c, KING);
    if (!k) return 0;
    const Square ks = static_cast<Square>(Bitboards::lsb(k));
    const int kf = Bitboards::file(ks);
    const int kr = Bitboards::rank(ks);
    const Bitboard own_pawns = pos.pieces(c, PAWN);
    int bonus = 0;
    for (int f = std::max(0, kf - 1); f <= std::min(7, kf + 1); ++f) {
        for (int step = 1; step <= 2; ++step) {
            const int r = (c == WHITE) ? kr + step : kr - step;
            if (r < 0 || r > 7) continue;
            if (own_pawns & Bitboards::square_bb(Bitboards::make_square(f, r))) {
                bonus += (step == 1) ? 12 : 6;
                break;
            }
        }
    }
    return bonus;
}

// Rook on open / semi-open files and knight outposts (white-relative caller).
void rook_and_outposts(const Position& pos, Color c, int& mg, int& eg) {
    mg = 0;
    eg = 0;
    const Bitboard own_pawns = pos.pieces(c, PAWN);
    const Bitboard enemy_pawns = pos.pieces(static_cast<Color>(1 - c), PAWN);
    const Bitboard all_pawns = own_pawns | enemy_pawns;

    Bitboard rooks = pos.pieces(c, ROOK);
    while (rooks) {
        const Square s = static_cast<Square>(Bitboards::lsb(rooks));
        Bitboards::pop_lsb(rooks);
        const Bitboard fbb = FILE_A << Bitboards::file(s);
        if (!(all_pawns & fbb)) {
            mg += 25;
            eg += 12;  // fully open file
        } else if (!(own_pawns & fbb)) {
            mg += 12;
            eg += 6;  // semi-open file
        }
    }

    // Knight outposts: defended by a friendly pawn and unassailable by enemy pawns.
    Bitboard knights = pos.pieces(c, KNIGHT);
    while (knights) {
        const Square s = static_cast<Square>(Bitboards::lsb(knights));
        Bitboards::pop_lsb(knights);
        const int f = Bitboards::file(s);
        const int r = Bitboards::rank(s);
        const int rel = (c == WHITE) ? r : 7 - r;
        if (rel < 3 || rel > 5) continue;  // only advanced outposts
        // Defended by own pawn?
        if (!(Bitboards::pawn_attacks(s, static_cast<Color>(1 - c)) & own_pawns)) continue;
        // No enemy pawn can attack the square (no enemy pawn on adjacent files ahead).
        Bitboard adj_ahead = 0;
        for (int af = std::max(0, f - 1); af <= std::min(7, f + 1); ++af) {
            if (af == f) continue;
            const Bitboard file_mask = FILE_A << af;
            const Bitboard ahead = (c == WHITE) ? ~((1ULL << ((r + 1) * 8)) - 1)
                                                : ((1ULL << (r * 8)) - 1);
            adj_ahead |= file_mask & ahead;
        }
        if (!(enemy_pawns & adj_ahead)) {
            mg += 22;
            eg += 14;
        }
    }
}

void piece_square(const Position& pos, Color c, int& mg, int& eg) {
    mg = 0;
    eg = 0;
    auto loop = [&](PieceType pt, int value, const int* tmg, const int* teg) {
        Bitboard b = pos.pieces(c, pt);
        while (b) {
            const Square s = static_cast<Square>(Bitboards::lsb(b));
            Bitboards::pop_lsb(b);
            const int idx = (c == WHITE) ? static_cast<int>(s) : 63 - static_cast<int>(s);
            mg += value + tmg[idx];
            eg += value + teg[idx];
        }
    };
    loop(PAWN, PAWN_VALUE, pawn_table, pawn_table);
    loop(KNIGHT, KNIGHT_VALUE, knight_table, knight_table);
    loop(BISHOP, BISHOP_VALUE, bishop_table, bishop_table);
    loop(ROOK, ROOK_VALUE, rook_table, rook_table);
    loop(QUEEN, QUEEN_VALUE, queen_table, queen_table);
    loop(KING, 0, king_mg_table, king_eg_table);
}

}  // namespace

int Evaluation::evaluate(const Position& pos) {
    int w_mg, w_eg, b_mg, b_eg;
    piece_square(pos, WHITE, w_mg, w_eg);
    piece_square(pos, BLACK, b_mg, b_eg);
    int mg = w_mg - b_mg;
    int eg = w_eg - b_eg;

    int pmg_w, peg_w, pmg_b, peg_b;
    pawn_structure(pos, WHITE, pmg_w, peg_w);
    pawn_structure(pos, BLACK, pmg_b, peg_b);
    mg += pmg_w - pmg_b;
    eg += peg_w - peg_b;

    if (Bitboards::popcount(pos.pieces(WHITE, BISHOP)) >= 2) { mg += 30; eg += 45; }
    if (Bitboards::popcount(pos.pieces(BLACK, BISHOP)) >= 2) { mg -= 30; eg -= 45; }

    const int mob = mobility_score(pos, WHITE) - mobility_score(pos, BLACK);
    mg += mob;
    eg += mob / 2;

    // Rook files and knight outposts.
    int rmg_w, reg_w, rmg_b, reg_b;
    rook_and_outposts(pos, WHITE, rmg_w, reg_w);
    rook_and_outposts(pos, BLACK, rmg_b, reg_b);
    mg += rmg_w - rmg_b;
    eg += reg_w - reg_b;

    // King safety (mostly a middlegame concern): attack pressure on the enemy
    // king minus pressure on our own, plus pawn shelter.
    const int danger_w = king_attack_units(pos, WHITE);   // White attacking Black king
    const int danger_b = king_attack_units(pos, BLACK);   // Black attacking White king
    const int ks_w = std::min(danger_w, 40) * std::min(danger_w, 40) / 8;
    const int ks_b = std::min(danger_b, 40) * std::min(danger_b, 40) / 8;
    mg += ks_w - ks_b;
    mg += pawn_shield(pos, WHITE) - pawn_shield(pos, BLACK);

    const int phase = game_phase(pos);
    int score = (mg * phase + eg * (kPhaseMax - phase)) / kPhaseMax;
    score += (pos.side_to_move() == WHITE) ? 10 : -10;
    return score;
}
