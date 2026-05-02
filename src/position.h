#pragma once

#include "bitboard.h"
#include "move.h"
#include <vector>
#include <string>

class Position {
public:
    Position();
    
    // FEN parsing and setup
    void set_fen(const std::string& fen);
    std::string get_fen() const;
    
    // Move generation
    void generate_pseudo_legal_moves(std::vector<Move>& moves) const;
    void generate_legal_moves(std::vector<Move>& moves) const;
    
    // Make/unmake moves
    void make_move(const Move& move);
    void unmake_move(const Move& move);
    
    // State queries
    bool is_check() const;
    bool is_checkmate() const;
    bool is_stalemate() const;
    bool is_in_check(Color c) const;
    
    // Board access
    inline Bitboard pieces(PieceType pt) const { return piece_bb[pt]; }
    inline Bitboard pieces(Color c) const { return color_bb[c]; }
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
    
private:
    uint64_t zkey_ = 0;

    struct NullSnap {
        Color stm;
        Square ep;
        uint8_t cr;
        int hm_clock;
        int fm_number;
    };
    std::vector<NullSnap> null_stack_;

    void rebuild_zobrist();
    // Bitboards for each piece type
    Bitboard piece_bb[6];
    // Bitboards for each color
    Bitboard color_bb[2];
    
    Color stm;
    int hm_clock;
    int fm_number;
    
    Square en_passant_square;
    uint8_t castling_rights;
    
    // History for unmake
    struct State {
        Bitboard piece_bb[6];
        Bitboard color_bb[2];
        Square en_passant_square;
        uint8_t castling_rights;
        int halfmove_clock;
    };
    std::vector<State> history;
    
    void place_piece(PieceType pt, Square s, Color c);
    void remove_piece(Square s);
    bool is_square_attacked(Square s, Color attacking_color) const;
};
