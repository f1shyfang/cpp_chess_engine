#include "bitboard.h"

uint64_t Bitboards::zb_piece[12][64];
uint64_t Bitboards::zb_castle[4];
uint64_t Bitboards::zb_ep_file[8];
uint64_t Bitboards::zb_black_to_move;

std::array<Bitboard, 64> Bitboards::pawn_attacks_table[2];
std::array<Bitboard, 64> Bitboards::knight_attacks_table;
std::array<Bitboard, 64> Bitboards::king_attacks_table;
std::array<Bitboard, 64> Bitboards::bishop_attacks_table[512];
std::array<Bitboard, 64> Bitboards::rook_attacks_table[4096];

// Helper: Generate knight attack pattern
static Bitboard generate_knight_attacks(Square s) {
    Bitboard attacks = 0;
    int file = Bitboards::file(s);
    int rank = Bitboards::rank(s);
    
    int knight_moves[8][2] = {
        {2, 1}, {2, -1}, {-2, 1}, {-2, -1},
        {1, 2}, {1, -2}, {-1, 2}, {-1, -2}
    };
    
    for (auto& move : knight_moves) {
        int nf = file + move[0];
        int nr = rank + move[1];
        if (nf >= 0 && nf < 8 && nr >= 0 && nr < 8) {
            attacks |= Bitboards::square_bb(Bitboards::make_square(nf, nr));
        }
    }
    return attacks;
}

// Helper: Generate king attack pattern
static Bitboard generate_king_attacks(Square s) {
    Bitboard attacks = 0;
    int file = Bitboards::file(s);
    int rank = Bitboards::rank(s);
    
    for (int df = -1; df <= 1; df++) {
        for (int dr = -1; dr <= 1; dr++) {
            if (df == 0 && dr == 0) continue;
            int nf = file + df;
            int nr = rank + dr;
            if (nf >= 0 && nf < 8 && nr >= 0 && nr < 8) {
                attacks |= Bitboards::square_bb(Bitboards::make_square(nf, nr));
            }
        }
    }
    return attacks;
}

// Helper: Generate pawn attacks
static Bitboard generate_pawn_attacks(Square s, Color c) {
    Bitboard attacks = 0;
    Bitboard bb = Bitboards::square_bb(s);
    
    if (c == WHITE) {
        attacks = ((bb & NOT_A_FILE) << 7) | ((bb & NOT_H_FILE) << 9);
    } else {
        attacks = ((bb & NOT_H_FILE) >> 7) | ((bb & NOT_A_FILE) >> 9);
    }
    
    return attacks;
}

// Helper: Generate sliding piece attacks (simple approach without magic)
static Bitboard generate_diagonal_attacks(Square s, Bitboard occupied) {
    Bitboard attacks = 0;
    int file = Bitboards::file(s);
    int rank = Bitboards::rank(s);
    
    // NE direction
    for (int f = file + 1, r = rank + 1; f < 8 && r < 8; f++, r++) {
        Square sq = Bitboards::make_square(f, r);
        attacks |= Bitboards::square_bb(sq);
        if (occupied & Bitboards::square_bb(sq)) break;
    }
    
    // NW direction
    for (int f = file - 1, r = rank + 1; f >= 0 && r < 8; f--, r++) {
        Square sq = Bitboards::make_square(f, r);
        attacks |= Bitboards::square_bb(sq);
        if (occupied & Bitboards::square_bb(sq)) break;
    }
    
    // SE direction
    for (int f = file + 1, r = rank - 1; f < 8 && r >= 0; f++, r--) {
        Square sq = Bitboards::make_square(f, r);
        attacks |= Bitboards::square_bb(sq);
        if (occupied & Bitboards::square_bb(sq)) break;
    }
    
    // SW direction
    for (int f = file - 1, r = rank - 1; f >= 0 && r >= 0; f--, r--) {
        Square sq = Bitboards::make_square(f, r);
        attacks |= Bitboards::square_bb(sq);
        if (occupied & Bitboards::square_bb(sq)) break;
    }
    
    return attacks;
}

static Bitboard generate_straight_attacks(Square s, Bitboard occupied) {
    Bitboard attacks = 0;
    int file = Bitboards::file(s);
    int rank = Bitboards::rank(s);
    
    // North
    for (int r = rank + 1; r < 8; r++) {
        Square sq = Bitboards::make_square(file, r);
        attacks |= Bitboards::square_bb(sq);
        if (occupied & Bitboards::square_bb(sq)) break;
    }
    
    // South
    for (int r = rank - 1; r >= 0; r--) {
        Square sq = Bitboards::make_square(file, r);
        attacks |= Bitboards::square_bb(sq);
        if (occupied & Bitboards::square_bb(sq)) break;
    }
    
    // East
    for (int f = file + 1; f < 8; f++) {
        Square sq = Bitboards::make_square(f, rank);
        attacks |= Bitboards::square_bb(sq);
        if (occupied & Bitboards::square_bb(sq)) break;
    }
    
    // West
    for (int f = file - 1; f >= 0; f--) {
        Square sq = Bitboards::make_square(f, rank);
        attacks |= Bitboards::square_bb(sq);
        if (occupied & Bitboards::square_bb(sq)) break;
    }
    
    return attacks;
}

static uint64_t splitmix64(uint64_t& x) {
    uint64_t z = (x += UINT64_C(0x9E3779B97F4A7C15));
    z = (z ^ (z >> 30)) * UINT64_C(0xBF58476D1CE4E5B9);
    z = (z ^ (z >> 27)) * UINT64_C(0x94D049BB133111EB);
    return z ^ (z >> 31);
}

static void init_engine_zobrist() {
    uint64_t seed = UINT64_C(0xC0FFEE1234567890);
    for (int i = 0; i < 12; i++) {
        for (int sq = 0; sq < 64; sq++) {
            Bitboards::zb_piece[i][sq] = splitmix64(seed);
        }
    }
    for (int i = 0; i < 4; i++) {
        Bitboards::zb_castle[i] = splitmix64(seed);
    }
    for (int i = 0; i < 8; i++) {
        Bitboards::zb_ep_file[i] = splitmix64(seed);
    }
    Bitboards::zb_black_to_move = splitmix64(seed);
}

void Bitboards::init() {
    // Initialize knight attacks
    for (int s = 0; s < 64; s++) {
        knight_attacks_table[s] = generate_knight_attacks(static_cast<Square>(s));
    }
    
    // Initialize king attacks
    for (int s = 0; s < 64; s++) {
        king_attacks_table[s] = generate_king_attacks(static_cast<Square>(s));
    }
    
    // Initialize pawn attacks
    for (int s = 0; s < 64; s++) {
        pawn_attacks_table[WHITE][s] = generate_pawn_attacks(static_cast<Square>(s), WHITE);
        pawn_attacks_table[BLACK][s] = generate_pawn_attacks(static_cast<Square>(s), BLACK);
    }

    init_engine_zobrist();
}

Bitboard Bitboards::pawn_attacks(Square s, Color c) {
    return pawn_attacks_table[c][s];
}

Bitboard Bitboards::knight_attacks(Square s) {
    return knight_attacks_table[s];
}

Bitboard Bitboards::king_attacks(Square s) {
    return king_attacks_table[s];
}

Bitboard Bitboards::bishop_attacks(Square s, Bitboard occupied) {
    return generate_diagonal_attacks(s, occupied);
}

Bitboard Bitboards::rook_attacks(Square s, Bitboard occupied) {
    return generate_straight_attacks(s, occupied);
}

Bitboard Bitboards::queen_attacks(Square s, Bitboard occupied) {
    return bishop_attacks(s, occupied) | rook_attacks(s, occupied);
}

Bitboard Bitboards::pawn_push_targets(Bitboard pawns, Color c, Bitboard empty) {
    if (c == WHITE) {
        return (pawns << 8) & empty;
    } else {
        return (pawns >> 8) & empty;
    }
}

Bitboard Bitboards::pawn_double_push_targets(Bitboard pawns, Color c, Bitboard empty) {
    if (c == WHITE) {
        Bitboard single = (pawns << 8) & empty;
        return (single << 8) & empty & RANK_4;
    } else {
        Bitboard single = (pawns >> 8) & empty;
        return (single >> 8) & empty & RANK_5;
    }
}
