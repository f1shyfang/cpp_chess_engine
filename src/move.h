#pragma once

#include "bitboard.h"
#include <cstdint>

// 32-bit move encoding.
//
//   bits  0- 5  from square (0-63)
//   bits  6-11  to square (0-63)
//   bits 12-14  moving piece type (PAWN..KING)
//   bit  15     capture flag
//   bits 16-18  promotion piece type (KNIGHT..QUEEN), or NO_PIECE if none
//   bit  19     en-passant capture flag
//   bit  20     castling flag
//   bit  21     double pawn push flag
//
// A default-constructed Move (data == 0) is the "null"/"none" sentinel: it
// decodes to from=A1, to=A1, piece=PAWN, no flags, which never appears as a
// real generated move.
struct Move {
    uint32_t data;

    Move() : data(0) {}

    static Move from_packed(uint32_t packed) {
        Move m;
        m.data = packed;
        return m;
    }

    Move(Square from, Square to, PieceType piece = PAWN, PieceType promotion = NO_PIECE,
         bool capture = false, bool en_passant = false, bool castle = false,
         bool double_push = false) {
        data = static_cast<uint32_t>(from) & 0x3F;
        data |= (static_cast<uint32_t>(to) & 0x3F) << 6;
        data |= (static_cast<uint32_t>(piece) & 0x7) << 12;
        data |= (capture ? 1u : 0u) << 15;
        data |= (static_cast<uint32_t>(promotion) & 0x7) << 16;
        data |= (en_passant ? 1u : 0u) << 19;
        data |= (castle ? 1u : 0u) << 20;
        data |= (double_push ? 1u : 0u) << 21;
    }

    inline Square from() const { return static_cast<Square>(data & 0x3F); }
    inline Square to() const { return static_cast<Square>((data >> 6) & 0x3F); }
    inline PieceType piece() const { return static_cast<PieceType>((data >> 12) & 0x7); }
    inline bool is_capture() const { return (data >> 15) & 1; }
    inline PieceType promotion() const { return static_cast<PieceType>((data >> 16) & 0x7); }
    inline bool is_promotion() const { return promotion() != NO_PIECE; }
    inline bool is_en_passant() const { return (data >> 19) & 1; }
    inline bool is_castle() const { return (data >> 20) & 1; }
    inline bool is_double_push() const { return (data >> 21) & 1; }

    inline bool is_null() const { return data == 0; }
    inline bool operator==(const Move& o) const { return data == o.data; }
    inline bool operator!=(const Move& o) const { return data != o.data; }
};
