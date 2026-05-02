#include "evaluation.h"

namespace {

int mobility_score(const Position& pos, Color c) {
    const Bitboard occ = pos.occupied();
    const Bitboard my = pos.pieces(c);
    const Bitboard not_mine = ~my;
    int s = 0;

    Bitboard kn = pos.pieces(KNIGHT) & my;
    while (kn) {
        const Square sq = static_cast<Square>(Bitboards::lsb(kn));
        Bitboards::pop_lsb(kn);
        s += 2 * Bitboards::popcount(Bitboards::knight_attacks(sq) & not_mine);
    }

    Bitboard bi = pos.pieces(BISHOP) & my;
    while (bi) {
        const Square sq = static_cast<Square>(Bitboards::lsb(bi));
        Bitboards::pop_lsb(bi);
        s += Bitboards::popcount(Bitboards::bishop_attacks(sq, occ) & not_mine);
    }

    Bitboard rk = pos.pieces(ROOK) & my;
    while (rk) {
        const Square sq = static_cast<Square>(Bitboards::lsb(rk));
        Bitboards::pop_lsb(rk);
        s += Bitboards::popcount(Bitboards::rook_attacks(sq, occ) & not_mine);
    }

    Bitboard qu = pos.pieces(QUEEN) & my;
    while (qu) {
        const Square sq = static_cast<Square>(Bitboards::lsb(qu));
        Bitboards::pop_lsb(qu);
        s += Bitboards::popcount(Bitboards::queen_attacks(sq, occ) & not_mine) / 2;
    }

    return s;
}

}  // namespace

int Evaluation::evaluate(const Position& pos) {
    int score = evaluate_pieces(pos, WHITE) - evaluate_pieces(pos, BLACK);

    const int wb = Bitboards::popcount(pos.pieces(BISHOP) & pos.pieces(WHITE));
    const int bb = Bitboards::popcount(pos.pieces(BISHOP) & pos.pieces(BLACK));
    if (wb >= 2) {
        score += 30;
    }
    if (bb >= 2) {
        score -= 30;
    }

    score += mobility_score(pos, WHITE) - mobility_score(pos, BLACK);

    return score;
}

int Evaluation::evaluate_pieces(const Position& pos, Color c) {
    int score = 0;

    Bitboard pawns = pos.pieces(PAWN) & pos.pieces(c);
    while (pawns) {
        Square s = static_cast<Square>(Bitboards::lsb(pawns));
        Bitboards::pop_lsb(pawns);
        Square eval_sq = c == WHITE ? s : static_cast<Square>(63 - s);
        score += PAWN_VALUE + pawn_table[eval_sq];
    }

    Bitboard knights = pos.pieces(KNIGHT) & pos.pieces(c);
    while (knights) {
        Square s = static_cast<Square>(Bitboards::lsb(knights));
        Bitboards::pop_lsb(knights);
        Square eval_sq = c == WHITE ? s : static_cast<Square>(63 - s);
        score += KNIGHT_VALUE + knight_table[eval_sq];
    }

    Bitboard bishops = pos.pieces(BISHOP) & pos.pieces(c);
    while (bishops) {
        Square s = static_cast<Square>(Bitboards::lsb(bishops));
        Bitboards::pop_lsb(bishops);
        Square eval_sq = c == WHITE ? s : static_cast<Square>(63 - s);
        score += BISHOP_VALUE + bishop_table[eval_sq];
    }

    Bitboard rooks = pos.pieces(ROOK) & pos.pieces(c);
    while (rooks) {
        Square s = static_cast<Square>(Bitboards::lsb(rooks));
        Bitboards::pop_lsb(rooks);
        Square eval_sq = c == WHITE ? s : static_cast<Square>(63 - s);
        score += ROOK_VALUE + rook_table[eval_sq];
    }

    Bitboard queens = pos.pieces(QUEEN) & pos.pieces(c);
    while (queens) {
        Square s = static_cast<Square>(Bitboards::lsb(queens));
        Bitboards::pop_lsb(queens);
        Square eval_sq = c == WHITE ? s : static_cast<Square>(63 - s);
        score += QUEEN_VALUE + queen_table[eval_sq];
    }

    Bitboard kings = pos.pieces(KING) & pos.pieces(c);
    while (kings) {
        Square s = static_cast<Square>(Bitboards::lsb(kings));
        Bitboards::pop_lsb(kings);
        Square eval_sq = c == WHITE ? s : static_cast<Square>(63 - s);
        score += king_table[eval_sq];
    }

    return score;
}

int Evaluation::evaluate_pawns(const Position& pos, Color c) {
    (void)pos;
    (void)c;
    return 0;
}
