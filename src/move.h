#pragma once

#include "bitboard.h"

struct Move {
    uint16_t data;
    
    Move() : data(0) {}
    Move(Square from, Square to, PieceType piece = PAWN, PieceType promotion = NO_PIECE, bool capture = false, bool en_passant = false, bool castle = false) {
        data = 0;
        data |= from;
        data |= (to << 6);
        data |= (piece << 12);
        data |= (promotion << 14);
        data |= (capture ? (1 << 15) : 0);
    }
    
    inline Square from() const { return static_cast<Square>(data & 0x3F); }
    inline Square to() const { return static_cast<Square>((data >> 6) & 0x3F); }
    inline PieceType piece() const { return static_cast<PieceType>((data >> 12) & 0x3); }
    inline PieceType promotion() const { return static_cast<PieceType>((data >> 14) & 0x3); }
    inline bool is_capture() const { return (data >> 15) & 1; }
};
