#pragma once

#include "bitboard.h"

struct Move {
    uint16_t data;
    
    Move() : data(0) {}
    static Move from_packed(uint16_t packed) {
        Move m;
        m.data = packed;
        return m;
    }
    Move(Square from, Square to, PieceType piece = PAWN, PieceType promotion = NO_PIECE, bool capture = false, bool en_passant = false, bool castle = false) {
        data = 0;
        data |= from;  // bits 0-5
        data |= (to << 6);  // bits 6-11
        data |= ((piece & 0x7) << 12);  // bits 12-14
        data |= (capture ? (1U << 15) : 0);  // bit 15
        // Store promotion in the high bits if needed (will need uint32_t for full info)
    }
    
    inline Square from() const { return static_cast<Square>(data & 0x3F); }
    inline Square to() const { return static_cast<Square>((data >> 6) & 0x3F); }
    inline PieceType piece() const { return static_cast<PieceType>((data >> 12) & 0x7); }
    inline bool is_capture() const { return (data >> 15) & 1; }
};
