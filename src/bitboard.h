#pragma once

#include <cstdint>
#include <array>

using Bitboard = uint64_t;

// Bitboard constants
constexpr Bitboard FILE_A = 0x0101010101010101ULL;
constexpr Bitboard FILE_H = 0x8080808080808080ULL;
constexpr Bitboard RANK_1 = 0x00000000000000FFULL;
constexpr Bitboard RANK_2 = 0x000000000000FF00ULL;
constexpr Bitboard RANK_4 = 0x00000000FF000000ULL;
constexpr Bitboard RANK_5 = 0x000000FF00000000ULL;
constexpr Bitboard RANK_7 = 0x00FF000000000000ULL;
constexpr Bitboard RANK_8 = 0xFF00000000000000ULL;

constexpr Bitboard NOT_A_FILE = ~FILE_A;
constexpr Bitboard NOT_H_FILE = ~FILE_H;
constexpr Bitboard NOT_AB_FILE = ~(FILE_A | (FILE_A << 1));
constexpr Bitboard NOT_GH_FILE = ~((FILE_H >> 1) | FILE_H);

// Square representation (0-63, a1=0, h8=63)
enum Square : int {
    A1 = 0, B1, C1, D1, E1, F1, G1, H1,
    A2 = 8, B2, C2, D2, E2, F2, G2, H2,
    A3 = 16, B3, C3, D3, E3, F3, G3, H3,
    A4 = 24, B4, C4, D4, E4, F4, G4, H4,
    A5 = 32, B5, C5, D5, E5, F5, G5, H5,
    A6 = 40, B6, C6, D6, E6, F6, G6, H6,
    A7 = 48, B7, C7, D7, E7, F7, G7, H7,
    A8 = 56, B8, C8, D8, E8, F8, G8, H8,
    NO_SQUARE = 64
};

// Piece types
enum PieceType : int {
    PAWN = 0, KNIGHT = 1, BISHOP = 2, ROOK = 3, QUEEN = 4, KING = 5, NO_PIECE = 6
};

// Colors
enum Color : int { WHITE = 0, BLACK = 1, NO_COLOR = 2 };

class Bitboards {
public:
    static void init();

    // Bit operations
    inline static int popcount(Bitboard b);
    inline static int lsb(Bitboard b);
    inline static int msb(Bitboard b);
    inline static Bitboard pop_lsb(Bitboard &b);

    // Square operations
    inline static Bitboard square_bb(Square s);
    inline static int file(Square s);
    inline static int rank(Square s);
    inline static Square make_square(int file, int rank);

    // Attack generation
    static Bitboard pawn_attacks(Square s, Color c);
    static Bitboard knight_attacks(Square s);
    static Bitboard bishop_attacks(Square s, Bitboard occupied);
    static Bitboard rook_attacks(Square s, Bitboard occupied);
    static Bitboard queen_attacks(Square s, Bitboard occupied);
    static Bitboard king_attacks(Square s);

    // Pawn utilities
    static Bitboard pawn_push_targets(Bitboard pawns, Color c, Bitboard empty);
    static Bitboard pawn_double_push_targets(Bitboard pawns, Color c, Bitboard empty);

    // Engine Zobrist (transposition table), initialized in init()
    static uint64_t zb_piece[12][64];
    static uint64_t zb_castle[4];
    static uint64_t zb_ep_file[8];
    static uint64_t zb_black_to_move;

private:
    static std::array<Bitboard, 64> pawn_attacks_table[2];
    static std::array<Bitboard, 64> knight_attacks_table;
    static std::array<Bitboard, 64> king_attacks_table;
    
    // For sliding pieces, we'll use simplified lookup (not full fancy magic yet)
    static std::array<Bitboard, 64> bishop_attacks_table[512];
    static std::array<Bitboard, 64> rook_attacks_table[4096];
};

// Inline implementations
inline int Bitboards::popcount(Bitboard b) {
    return __builtin_popcountll(b);
}

inline int Bitboards::lsb(Bitboard b) {
    return __builtin_ctzll(b);
}

inline int Bitboards::msb(Bitboard b) {
    return 63 - __builtin_clzll(b);
}

inline Bitboard Bitboards::pop_lsb(Bitboard &b) {
    Bitboard lsb_bit = b & -b;
    b ^= lsb_bit;
    return lsb_bit;
}

inline Bitboard Bitboards::square_bb(Square s) {
    return 1ULL << s;
}

inline int Bitboards::file(Square s) {
    return s % 8;
}

inline int Bitboards::rank(Square s) {
    return s / 8;
}

inline Square Bitboards::make_square(int file, int rank) {
    return static_cast<Square>(rank * 8 + file);
}
