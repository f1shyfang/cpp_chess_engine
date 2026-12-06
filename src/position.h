#pragma once

#include "bitboard.h"
#include "move.h"
#include <vector>
#include <string>

// Castling-right bit masks (matches FEN order KQkq).
enum CastlingRight : uint8_t {
    WHITE_OO = 1,   // White king-side  (K)
    WHITE_OOO = 2,  // White queen-side (Q)
    BLACK_OO = 4,   // Black king-side  (k)
    BLACK_OOO = 8,  // Black queen-side (q)
};

class Position {
public:
    // Reversible-move snapshot returned by make_move() and consumed by
    // unmake_move().  Contains only the fields that cannot be reconstructed
    // from the Move alone; the bitboards are NOT snapshotted.
    struct State {
        Square ep_square;
        uint8_t castling_rights;
        int halfmove_clock;
        PieceType captured;      // NO_PIECE if no capture
        Square captured_square;  // ep: pawn square (to±8); else: to
        uint64_t zkey;
    };

    Position();

    // FEN parsing and setup
    void set_fen(const std::string& fen);
    std::string get_fen() const;
    void set_chess960(bool v) { chess960_ = v; }
    bool chess960() const { return chess960_; }

    // Move generation
    void generate_pseudo_legal_moves(std::vector<Move>& moves) const;
    void generate_legal_moves(std::vector<Move>& moves) const;

    // Make/unmake moves.  make_move returns a State that unmake_move uses to
    // restore the position incrementally (no bitboard snapshots).
    State make_move(const Move& move);
    void unmake_move(const Move& move, const State& st);

    // State queries
    bool is_check() const;
    bool is_checkmate() const;
    bool is_stalemate() const;
    bool is_in_check(Color c) const;

    // Draw detection
    bool is_insufficient_material() const;
    // Returns true if the current position has occurred `count` times total
    // (including now) within the reversible-move window.
    bool is_repetition(int count) const;
    // Convenience: true if the position is an immediate draw by the fifty-move
    // rule, threefold repetition, or insufficient material.
    bool is_draw() const;

    // Board access
    inline Bitboard pieces(PieceType pt) const { return piece_bb[pt]; }
    inline Bitboard pieces(Color c) const { return color_bb[c]; }
    inline Bitboard pieces(Color c, PieceType pt) const { return piece_bb[pt] & color_bb[c]; }
    inline Bitboard occupied() const { return color_bb[WHITE] | color_bb[BLACK]; }
    inline Bitboard empty() const { return ~occupied(); }

    inline Color side_to_move() const { return stm; }
    inline int halfmove_clock() const { return hm_clock; }
    inline int fullmove_number() const { return fm_number; }
    inline Square en_passant() const { return en_passant_square; }
    inline uint8_t castling_bits() const { return castling_rights; }

    uint64_t zobrist_key() const { return zkey_; }
    void null_move();
    void unnul_move();

    // Piece at square
    int piece_on(Square s) const;
    Color color_on(Square s) const;

private:
    uint64_t zkey_ = 0;
    bool chess960_ = false;

    struct NullSnap {
        Square ep;
        int hm_clock;
        uint64_t key;
    };
    std::vector<NullSnap> null_stack_;

    void rebuild_zobrist();

    Bitboard piece_bb[6];
    Bitboard color_bb[2];

    Color stm;
    int hm_clock;
    int fm_number;

    Square en_passant_square;
    uint8_t castling_rights;
    // From-square of the castling rook for each right (index: 0=WHITE_OO,
    // 1=WHITE_OOO, 2=BLACK_OO, 3=BLACK_OOO). Supports Chess960 / X-FEN.
    Square castle_rook_[4]{NO_SQUARE, NO_SQUARE, NO_SQUARE, NO_SQUARE};

    // Zobrist keys of positions reached, used for repetition detection.
    std::vector<uint64_t> rep_history;

    void place_piece(PieceType pt, Square s, Color c);
    void remove_piece(Square s);
    bool is_square_attacked(Square s, Color attacking_color) const;
    bool is_square_attacked_on(Square s, Color attacking_color,
                               const Bitboard (&pc)[6],
                               const Bitboard (&col)[2]) const;
    bool is_in_check_on(Color c,
                        const Bitboard (&pc)[6],
                        const Bitboard (&col)[2]) const;

    void gen_pawn_moves(std::vector<Move>& moves, Bitboard my, Bitboard enemy) const;
    void gen_castling_moves(std::vector<Move>& moves) const;

    // Lightweight legality test: operates on local bitboard copies so no
    // member mutation occurs; fully const.
    bool move_is_legal(const Move& move) const;
};
