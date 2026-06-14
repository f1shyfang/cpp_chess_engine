#include "book.h"
#include "bitboard.h"
#include <fstream>

#include "polyglot_keys.inc"

namespace {

bool ep_polyglot_usable(const Position& pos) {
    if (pos.en_passant() == NO_SQUARE) {
        return false;
    }
    const Square ep = pos.en_passant();
    const Bitboard ep_bb = Bitboards::square_bb(ep);
    const Color us = pos.side_to_move();
    if (us == WHITE) {
        const Bitboard attackers = ((ep_bb & NOT_A_FILE) >> 9) | ((ep_bb & NOT_H_FILE) >> 7);
        return (attackers & pos.pieces(WHITE) & pos.pieces(PAWN)) != 0;
    }
    const Bitboard attackers = ((ep_bb & NOT_A_FILE) << 7) | ((ep_bb & NOT_H_FILE) << 9);
    return (attackers & pos.pieces(BLACK) & pos.pieces(PAWN)) != 0;
}

uint64_t read_be_u64(const uint8_t* p) {
    uint64_t v = 0;
    for (int i = 0; i < 8; ++i) {
        v = (v << 8) | p[i];
    }
    return v;
}

uint16_t read_be_u16(const uint8_t* p) {
    return (static_cast<uint16_t>(p[0]) << 8) | p[1];
}

bool polyglot_raw_to_move(const Position& pos, uint16_t raw, Move& out) {
    const Square to = static_cast<Square>(raw & 63);
    const Square from = static_cast<Square>((raw >> 6) & 63);
    const int prom_part = (raw >> 12) & 7;

    std::vector<Move> legals;
    pos.generate_legal_moves(legals);
    std::vector<Move> matches;
    matches.reserve(4);
    for (const Move& m : legals) {
        if (m.from() == from && m.to() == to) {
            matches.push_back(m);
        }
    }
    if (matches.empty()) {
        return false;
    }
    if (matches.size() == 1) {
        out = matches[0];
        return true;
    }
    // Multiple moves share from/to only for promotions; pick the one matching
    // the Polyglot promotion code (1=N, 2=B, 3=R, 4=Q).
    if (prom_part >= 1 && prom_part <= 4) {
        const PieceType want = static_cast<PieceType>(prom_part);  // KNIGHT..QUEEN
        for (const Move& m : matches) {
            if (m.promotion() == want) {
                out = m;
                return true;
            }
        }
    }
    out = matches[0];
    return true;
}

}  // namespace

uint64_t polyglot_key(const Position& pos) {
    uint64_t k = 0;
    for (int sq = 0; sq < 64; ++sq) {
        const Square s = static_cast<Square>(sq);
        const int pt = pos.piece_on(s);
        if (pt == NO_PIECE) {
            continue;
        }
        const Bitboard bb = Bitboards::square_bb(s);
        const int pivot = (pos.pieces(WHITE) & bb) ? 0 : 1;
        const int piece_index = pt * 2 + pivot;
        k ^= POLYGLOT_RANDOM[64 * piece_index + sq];
    }
    const uint8_t cr = pos.castling_bits();
    if (cr & 1) {
        k ^= POLYGLOT_RANDOM[768];
    }
    if (cr & 2) {
        k ^= POLYGLOT_RANDOM[769];
    }
    if (cr & 4) {
        k ^= POLYGLOT_RANDOM[770];
    }
    if (cr & 8) {
        k ^= POLYGLOT_RANDOM[771];
    }
    if (ep_polyglot_usable(pos)) {
        k ^= POLYGLOT_RANDOM[772 + Bitboards::file(pos.en_passant())];
    }
    if (pos.side_to_move() == WHITE) {
        k ^= POLYGLOT_RANDOM[780];
    }
    return k;
}

void OpeningBook::set_path(std::string path) {
    path_ = std::move(path);
    reload();
}

void OpeningBook::reload() {
    data_.clear();
    if (path_.empty()) {
        return;
    }
    std::ifstream f(path_, std::ios::binary);
    if (!f) {
        return;
    }
    f.seekg(0, std::ios::end);
    const std::streamoff sz = f.tellg();
    f.seekg(0, std::ios::beg);
    if (sz <= 0 || (sz % 16) != 0) {
        return;
    }
    data_.resize(static_cast<size_t>(sz));
    f.read(reinterpret_cast<char*>(data_.data()), sz);
}

bool OpeningBook::probe(const Position& pos, Move& out) const {
    if (!enabled_ || data_.empty() || (data_.size() % 16) != 0) {
        return false;
    }
    const uint64_t key = polyglot_key(pos);
    const size_t n = data_.size() / 16;
    size_t lo = 0;
    size_t hi = n;
    while (lo < hi) {
        const size_t mid = (lo + hi) / 2;
        const uint8_t* e = data_.data() + mid * 16;
        const uint64_t mk = read_be_u64(e);
        if (mk < key) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    if (lo >= n) {
        return false;
    }
    uint16_t best_raw = 0;
    uint32_t best_w = 0;
    for (size_t i = lo; i < n; ++i) {
        const uint8_t* e = data_.data() + i * 16;
        const uint64_t mk = read_be_u64(e);
        if (mk != key) {
            break;
        }
        const uint16_t mv = read_be_u16(e + 8);
        const uint16_t w = read_be_u16(e + 10);
        if (w >= best_w) {
            best_w = w;
            best_raw = mv;
        }
    }
    if (best_raw == 0) {
        return false;
    }
    Move m;
    if (!polyglot_raw_to_move(pos, best_raw, m)) {
        return false;
    }
    out = m;
    return true;
}
