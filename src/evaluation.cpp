#include "evaluation.h"

int Evaluation::evaluate(const Position& pos) {
    int score = 0;
    
    // Material + piece-square tables
    score += evaluate_pieces(pos, WHITE) - evaluate_pieces(pos, BLACK);
    
    return score;
}

int Evaluation::evaluate_pieces(const Position& pos, Color c) {
    int score = 0;
    
    // Pawns
    Bitboard pawns = pos.pieces(PAWN) & pos.pieces(c);
    while (pawns) {
        Square s = static_cast<Square>(Bitboards::lsb(pawns));
        Bitboards::pop_lsb(pawns);
        Square eval_sq = c == WHITE ? s : static_cast<Square>(63 - s);
        score += PAWN_VALUE + pawn_table[eval_sq];
    }
    
    // Knights
    Bitboard knights = pos.pieces(KNIGHT) & pos.pieces(c);
    while (knights) {
        Square s = static_cast<Square>(Bitboards::lsb(knights));
        Bitboards::pop_lsb(knights);
        Square eval_sq = c == WHITE ? s : static_cast<Square>(63 - s);
        score += KNIGHT_VALUE + knight_table[eval_sq];
    }
    
    // Bishops
    Bitboard bishops = pos.pieces(BISHOP) & pos.pieces(c);
    while (bishops) {
        Square s = static_cast<Square>(Bitboards::lsb(bishops));
        Bitboards::pop_lsb(bishops);
        Square eval_sq = c == WHITE ? s : static_cast<Square>(63 - s);
        score += BISHOP_VALUE + bishop_table[eval_sq];
    }
    
    // Rooks
    Bitboard rooks = pos.pieces(ROOK) & pos.pieces(c);
    while (rooks) {
        Square s = static_cast<Square>(Bitboards::lsb(rooks));
        Bitboards::pop_lsb(rooks);
        Square eval_sq = c == WHITE ? s : static_cast<Square>(63 - s);
        score += ROOK_VALUE + rook_table[eval_sq];
    }
    
    // Queens
    Bitboard queens = pos.pieces(QUEEN) & pos.pieces(c);
    while (queens) {
        Square s = static_cast<Square>(Bitboards::lsb(queens));
        Bitboards::pop_lsb(queens);
        Square eval_sq = c == WHITE ? s : static_cast<Square>(63 - s);
        score += QUEEN_VALUE + queen_table[eval_sq];
    }
    
    // King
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
    return 0;
}
