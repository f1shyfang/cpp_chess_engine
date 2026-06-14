#include "bitboard.h"
#include <vector>

uint64_t Bitboards::zb_piece[12][64];
uint64_t Bitboards::zb_castle[4];
uint64_t Bitboards::zb_ep_file[8];
uint64_t Bitboards::zb_black_to_move;

std::array<Bitboard, 64> Bitboards::pawn_attacks_table[2];
std::array<Bitboard, 64> Bitboards::knight_attacks_table;
std::array<Bitboard, 64> Bitboards::king_attacks_table;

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

// ---- Magic bitboards for sliding pieces ----
namespace {

struct Magic {
    Bitboard mask = 0;
    uint64_t magic = 0;
    Bitboard* attacks = nullptr;
    unsigned shift = 0;
    inline unsigned index(Bitboard occ) const {
        return static_cast<unsigned>(((occ & mask) * magic) >> shift);
    }
};

Magic g_rook_magic[64];
Magic g_bishop_magic[64];
// Sizes for plain magic bitboards.
Bitboard g_rook_table[102400];
Bitboard g_bishop_table[5248];

Bitboard rook_mask(int sq) {
    Bitboard r = 0;
    const int rk = sq / 8, fl = sq % 8;
    for (int i = rk + 1; i <= 6; ++i) r |= 1ULL << (fl + i * 8);
    for (int i = rk - 1; i >= 1; --i) r |= 1ULL << (fl + i * 8);
    for (int i = fl + 1; i <= 6; ++i) r |= 1ULL << (i + rk * 8);
    for (int i = fl - 1; i >= 1; --i) r |= 1ULL << (i + rk * 8);
    return r;
}

Bitboard bishop_mask(int sq) {
    Bitboard r = 0;
    const int rk = sq / 8, fl = sq % 8;
    for (int i = rk + 1, j = fl + 1; i <= 6 && j <= 6; ++i, ++j) r |= 1ULL << (j + i * 8);
    for (int i = rk + 1, j = fl - 1; i <= 6 && j >= 1; ++i, --j) r |= 1ULL << (j + i * 8);
    for (int i = rk - 1, j = fl + 1; i >= 1 && j <= 6; --i, ++j) r |= 1ULL << (j + i * 8);
    for (int i = rk - 1, j = fl - 1; i >= 1 && j >= 1; --i, --j) r |= 1ULL << (j + i * 8);
    return r;
}

// Reference attacks (rays stopping at and including the first blocker).
Bitboard ray_attacks(int sq, Bitboard occ, const int dirs[][2], int ndir) {
    Bitboard r = 0;
    const int rk = sq / 8, fl = sq % 8;
    for (int d = 0; d < ndir; ++d) {
        int f = fl + dirs[d][0], k = rk + dirs[d][1];
        while (f >= 0 && f < 8 && k >= 0 && k < 8) {
            const Square t = static_cast<Square>(k * 8 + f);
            r |= 1ULL << t;
            if (occ & (1ULL << t)) break;
            f += dirs[d][0];
            k += dirs[d][1];
        }
    }
    return r;
}

uint64_t magic_rng(uint64_t& s) {
    s ^= s >> 12;
    s ^= s << 25;
    s ^= s >> 27;
    return s * 0x2545F4914F6CDD1DULL;
}

void init_magics(bool bishop, Magic table[64], Bitboard* pool) {
    static const int rook_dirs[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    static const int bishop_dirs[4][2] = {{1, 1}, {1, -1}, {-1, 1}, {-1, -1}};
    const int(*dirs)[2] = bishop ? bishop_dirs : rook_dirs;

    uint64_t rng = 0x1234567890ABCDEFULL;
    Bitboard* ptr = pool;

    for (int sq = 0; sq < 64; ++sq) {
        Magic& m = table[sq];
        m.mask = bishop ? bishop_mask(sq) : rook_mask(sq);
        const int bits = __builtin_popcountll(m.mask);
        const int size = 1 << bits;
        m.shift = 64 - bits;
        m.attacks = ptr;
        ptr += size;

        // Enumerate occupancy subsets and their reference attacks.
        std::vector<Bitboard> occs(size), refs(size);
        Bitboard occ = 0;
        for (int i = 0; i < size; ++i) {
            occs[i] = occ;
            refs[i] = ray_attacks(sq, occ, dirs, 4);
            occ = (occ - m.mask) & m.mask;  // carry-rippler over subsets
        }

        // Search for a magic with no destructive collisions.
        std::vector<int> epoch(size, 0);
        int cur = 0;
        for (;;) {
            uint64_t cand = magic_rng(rng) & magic_rng(rng) & magic_rng(rng);
            // Quick reject: high bits of mask*magic must be populated.
            if (__builtin_popcountll((m.mask * cand) & 0xFF00000000000000ULL) < 6) continue;
            m.magic = cand;
            ++cur;
            bool ok = true;
            for (int i = 0; i < size; ++i) {
                const unsigned idx = m.index(occs[i]);
                if (epoch[idx] < cur) {
                    epoch[idx] = cur;
                    m.attacks[idx] = refs[i];
                } else if (m.attacks[idx] != refs[i]) {
                    ok = false;
                    break;
                }
            }
            if (ok) break;
        }
    }
}

}  // namespace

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

    init_magics(false, g_rook_magic, g_rook_table);
    init_magics(true, g_bishop_magic, g_bishop_table);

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
    const Magic& m = g_bishop_magic[s];
    return m.attacks[m.index(occupied)];
}

Bitboard Bitboards::rook_attacks(Square s, Bitboard occupied) {
    const Magic& m = g_rook_magic[s];
    return m.attacks[m.index(occupied)];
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
