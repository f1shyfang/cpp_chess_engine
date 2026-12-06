#include "position.h"
#include <algorithm>
#include <cctype>
#include <sstream>
#include <utility>

namespace {
constexpr const char* kStartFen =
    "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
}

Position::Position()
    : stm(WHITE), hm_clock(0), fm_number(1), en_passant_square(NO_SQUARE),
      castling_rights(0) {
    for (int i = 0; i < 6; i++) piece_bb[i] = 0;
    for (int i = 0; i < 2; i++) color_bb[i] = 0;
    set_fen(kStartFen);
}

void Position::place_piece(PieceType pt, Square s, Color c) {
    piece_bb[pt] |= Bitboards::square_bb(s);
    color_bb[c] |= Bitboards::square_bb(s);
}

void Position::remove_piece(Square s) {
    const Bitboard mask = ~Bitboards::square_bb(s);
    for (int i = 0; i < 6; i++) piece_bb[i] &= mask;
    for (int i = 0; i < 2; i++) color_bb[i] &= mask;
}

int Position::piece_on(Square s) const {
    const Bitboard bb = Bitboards::square_bb(s);
    for (int i = 0; i < 6; i++) {
        if (piece_bb[i] & bb) return i;
    }
    return NO_PIECE;
}

Color Position::color_on(Square s) const {
    const Bitboard bb = Bitboards::square_bb(s);
    if (color_bb[WHITE] & bb) return WHITE;
    if (color_bb[BLACK] & bb) return BLACK;
    return NO_COLOR;
}

void Position::set_fen(const std::string& fen) {
    std::istringstream ss(fen);
    std::string board_str, side_str, castling_str, en_passant_str;
    ss >> board_str >> side_str >> castling_str >> en_passant_str;

    for (int i = 0; i < 6; i++) piece_bb[i] = 0;
    for (int i = 0; i < 2; i++) color_bb[i] = 0;

    int sq = 56;
    for (char c : board_str) {
        if (c == '/') {
            sq -= 16;
        } else if (std::isdigit(static_cast<unsigned char>(c))) {
            sq += (c - '0');
        } else {
            Color color = std::isupper(static_cast<unsigned char>(c)) ? WHITE : BLACK;
            PieceType pt;
            switch (std::tolower(static_cast<unsigned char>(c))) {
                case 'p': pt = PAWN; break;
                case 'n': pt = KNIGHT; break;
                case 'b': pt = BISHOP; break;
                case 'r': pt = ROOK; break;
                case 'q': pt = QUEEN; break;
                case 'k': pt = KING; break;
                default: continue;
            }
            if (sq >= 0 && sq < 64) {
                place_piece(pt, static_cast<Square>(sq), color);
            }
            sq++;
        }
    }

    stm = (side_str == "w") ? WHITE : BLACK;

    castling_rights = 0;
    for (int i = 0; i < 4; ++i) castle_rook_[i] = NO_SQUARE;
    if (castling_str != "-") {
        for (char c : castling_str) {
            const bool white = std::isupper(static_cast<unsigned char>(c));
            const Color col = white ? WHITE : BLACK;
            const int back = white ? 0 : 7;
            // King file for this color (needed to classify side and resolve K/Q).
            const Bitboard kbb = piece_bb[KING] & color_bb[col];
            if (!kbb) continue;
            const int kf = Bitboards::file(static_cast<Square>(Bitboards::lsb(kbb)));
            const char lc = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));

            int rook_file = -1;
            bool kingside = false;
            if (lc == 'k') {
                // Outermost rook to the king-side (towards file h).
                for (int f = 7; f > kf; --f) {
                    if (piece_bb[ROOK] & color_bb[col] &
                        Bitboards::square_bb(Bitboards::make_square(f, back))) {
                        rook_file = f;
                        break;
                    }
                }
                kingside = true;
            } else if (lc == 'q') {
                for (int f = 0; f < kf; ++f) {
                    if (piece_bb[ROOK] & color_bb[col] &
                        Bitboards::square_bb(Bitboards::make_square(f, back))) {
                        rook_file = f;
                        break;
                    }
                }
                kingside = false;
            } else if (lc >= 'a' && lc <= 'h') {
                rook_file = lc - 'a';  // Shredder / X-FEN explicit file
                kingside = rook_file > kf;
            } else {
                continue;
            }
            if (rook_file < 0) continue;

            const int idx = (col == WHITE ? 0 : 2) + (kingside ? 0 : 1);
            castling_rights |= static_cast<uint8_t>(1 << idx);
            castle_rook_[idx] = Bitboards::make_square(rook_file, back);
        }
    }

    if (en_passant_str != "-" && en_passant_str.size() >= 2) {
        int file = en_passant_str[0] - 'a';
        int rank = en_passant_str[1] - '1';
        if (file >= 0 && file < 8 && rank >= 0 && rank < 8) {
            en_passant_square = Bitboards::make_square(file, rank);
        } else {
            en_passant_square = NO_SQUARE;
        }
    } else {
        en_passant_square = NO_SQUARE;
    }

    hm_clock = 0;
    fm_number = 1;
    std::string hm_str, fm_str;
    if (ss >> hm_str) {
        try { hm_clock = std::stoi(hm_str); } catch (...) { hm_clock = 0; }
    }
    if (ss >> fm_str) {
        try { fm_number = std::stoi(fm_str); } catch (...) { fm_number = 1; }
    }

    null_stack_.clear();
    rebuild_zobrist();
    rep_history.clear();
    rep_history.push_back(zkey_);
}

std::string Position::get_fen() const {
    std::string fen;
    for (int rank = 7; rank >= 0; --rank) {
        int empty = 0;
        for (int file = 0; file < 8; ++file) {
            const Square s = Bitboards::make_square(file, rank);
            const int pt = piece_on(s);
            if (pt == NO_PIECE) {
                ++empty;
                continue;
            }
            if (empty) {
                fen += static_cast<char>('0' + empty);
                empty = 0;
            }
            const char* sym = "pnbrqk";
            char c = sym[pt];
            if (color_on(s) == WHITE) c = static_cast<char>(std::toupper(c));
            fen += c;
        }
        if (empty) fen += static_cast<char>('0' + empty);
        if (rank > 0) fen += '/';
    }

    fen += ' ';
    fen += (stm == WHITE) ? 'w' : 'b';

    fen += ' ';
    std::string cr;
    if (chess960_) {
        // Shredder-FEN: rook file letter (uppercase = White).
        if ((castling_rights & WHITE_OO) && castle_rook_[0] != NO_SQUARE)
            cr += static_cast<char>('A' + Bitboards::file(castle_rook_[0]));
        if ((castling_rights & WHITE_OOO) && castle_rook_[1] != NO_SQUARE)
            cr += static_cast<char>('A' + Bitboards::file(castle_rook_[1]));
        if ((castling_rights & BLACK_OO) && castle_rook_[2] != NO_SQUARE)
            cr += static_cast<char>('a' + Bitboards::file(castle_rook_[2]));
        if ((castling_rights & BLACK_OOO) && castle_rook_[3] != NO_SQUARE)
            cr += static_cast<char>('a' + Bitboards::file(castle_rook_[3]));
    } else {
        if (castling_rights & WHITE_OO) cr += 'K';
        if (castling_rights & WHITE_OOO) cr += 'Q';
        if (castling_rights & BLACK_OO) cr += 'k';
        if (castling_rights & BLACK_OOO) cr += 'q';
    }
    fen += cr.empty() ? "-" : cr;

    fen += ' ';
    if (en_passant_square == NO_SQUARE) {
        fen += '-';
    } else {
        fen += static_cast<char>('a' + Bitboards::file(en_passant_square));
        fen += static_cast<char>('1' + Bitboards::rank(en_passant_square));
    }

    fen += ' ';
    fen += std::to_string(hm_clock);
    fen += ' ';
    fen += std::to_string(fm_number);
    return fen;
}

void Position::rebuild_zobrist() {
    uint64_t k = 0;
    for (int sq = 0; sq < 64; ++sq) {
        const Square s = static_cast<Square>(sq);
        const int pt = piece_on(s);
        if (pt == NO_PIECE) continue;
        const Color c = color_on(s);
        if (c == NO_COLOR) continue;
        k ^= Bitboards::zb_piece[c * 6 + pt][s];
    }
    if (castling_rights & WHITE_OO) k ^= Bitboards::zb_castle[0];
    if (castling_rights & WHITE_OOO) k ^= Bitboards::zb_castle[1];
    if (castling_rights & BLACK_OO) k ^= Bitboards::zb_castle[2];
    if (castling_rights & BLACK_OOO) k ^= Bitboards::zb_castle[3];
    if (en_passant_square != NO_SQUARE) {
        k ^= Bitboards::zb_ep_file[Bitboards::file(en_passant_square)];
    }
    if (stm == BLACK) k ^= Bitboards::zb_black_to_move;
    zkey_ = k;
}

void Position::null_move() {
    NullSnap snap{en_passant_square, hm_clock, zkey_};
    null_stack_.push_back(snap);
    uint64_t k = zkey_;
    if (en_passant_square != NO_SQUARE) {
        k ^= Bitboards::zb_ep_file[Bitboards::file(en_passant_square)];
    }
    k ^= Bitboards::zb_black_to_move;
    en_passant_square = NO_SQUARE;
    stm = static_cast<Color>(1 - stm);
    zkey_ = k;
}

void Position::unnul_move() {
    if (null_stack_.empty()) return;
    const NullSnap snap = null_stack_.back();
    null_stack_.pop_back();
    stm = static_cast<Color>(1 - stm);
    en_passant_square = snap.ep;
    hm_clock = snap.hm_clock;
    zkey_ = snap.key;
}

void Position::gen_pawn_moves(std::vector<Move>& moves, Bitboard my, Bitboard enemy) const {
    const Bitboard empty_sq = empty();
    Bitboard pawns = piece_bb[PAWN] & my;
    const int promo_rank = (stm == WHITE) ? 7 : 0;
    const int start_rank = (stm == WHITE) ? 1 : 6;
    const int push_dir = (stm == WHITE) ? 8 : -8;

    while (pawns) {
        const Square from = static_cast<Square>(Bitboards::lsb(pawns));
        Bitboards::pop_lsb(pawns);

        // Single push
        const Square to = static_cast<Square>(from + push_dir);
        if (to >= A1 && to <= H8 && (empty_sq & Bitboards::square_bb(to))) {
            if (Bitboards::rank(to) == promo_rank) {
                moves.push_back(Move(from, to, PAWN, QUEEN));
                moves.push_back(Move(from, to, PAWN, ROOK));
                moves.push_back(Move(from, to, PAWN, BISHOP));
                moves.push_back(Move(from, to, PAWN, KNIGHT));
            } else {
                moves.push_back(Move(from, to, PAWN));
                // Double push
                if (Bitboards::rank(from) == start_rank) {
                    const Square dbl = static_cast<Square>(from + 2 * push_dir);
                    if (empty_sq & Bitboards::square_bb(dbl)) {
                        moves.push_back(Move(from, dbl, PAWN, NO_PIECE, false, false, false, true));
                    }
                }
            }
        }

        // Captures (including promotions and en passant)
        Bitboard attacks = Bitboards::pawn_attacks(from, stm);
        Bitboard caps = attacks & enemy;
        while (caps) {
            const Square cto = static_cast<Square>(Bitboards::lsb(caps));
            Bitboards::pop_lsb(caps);
            if (Bitboards::rank(cto) == promo_rank) {
                moves.push_back(Move(from, cto, PAWN, QUEEN, true));
                moves.push_back(Move(from, cto, PAWN, ROOK, true));
                moves.push_back(Move(from, cto, PAWN, BISHOP, true));
                moves.push_back(Move(from, cto, PAWN, KNIGHT, true));
            } else {
                moves.push_back(Move(from, cto, PAWN, NO_PIECE, true));
            }
        }

        // En passant
        if (en_passant_square != NO_SQUARE &&
            (attacks & Bitboards::square_bb(en_passant_square))) {
            moves.push_back(Move(from, en_passant_square, PAWN, NO_PIECE, true, true));
        }
    }
}

void Position::gen_castling_moves(std::vector<Move>& moves) const {
    if (is_in_check(stm)) return;  // cannot castle out of check
    const Bitboard occ = occupied();
    const Color them = static_cast<Color>(1 - stm);
    const Bitboard kbb = piece_bb[KING] & color_bb[stm];
    if (!kbb) return;
    const Square king_sq = static_cast<Square>(Bitboards::lsb(kbb));
    const int back = (stm == WHITE) ? 0 : 7;

    // Inclusive same-rank segment bitboard between two files on `back`.
    auto seg = [&](int f1, int f2) {
        if (f1 > f2) std::swap(f1, f2);
        Bitboard b = 0;
        for (int f = f1; f <= f2; ++f) b |= Bitboards::square_bb(Bitboards::make_square(f, back));
        return b;
    };

    const int base_idx = (stm == WHITE) ? 0 : 2;
    for (int side = 0; side < 2; ++side) {  // 0 = king-side, 1 = queen-side
        const int idx = base_idx + side;
        if (!(castling_rights & (1 << idx))) continue;
        const Square rook_from = castle_rook_[idx];
        if (rook_from == NO_SQUARE) continue;

        const bool kingside = (side == 0);
        const Square king_dest = Bitboards::make_square(kingside ? 6 : 2, back);  // g / c
        const Square rook_dest = Bitboards::make_square(kingside ? 5 : 3, back);  // f / d

        // All squares the king and rook traverse must be empty, except for the
        // king's own square and the castling rook's square.
        Bitboard must_empty = seg(Bitboards::file(king_sq), Bitboards::file(king_dest)) |
                              seg(Bitboards::file(rook_from), Bitboards::file(rook_dest));
        must_empty &= ~(Bitboards::square_bb(king_sq) | Bitboards::square_bb(rook_from));
        if (occ & must_empty) continue;

        // No square the king passes over (or lands on) may be attacked.
        const Bitboard king_path = seg(Bitboards::file(king_sq), Bitboards::file(king_dest));
        bool attacked = false;
        Bitboard p = king_path;
        while (p) {
            const Square s = static_cast<Square>(Bitboards::lsb(p));
            Bitboards::pop_lsb(p);
            if (is_square_attacked(s, them)) { attacked = true; break; }
        }
        if (attacked) continue;

        // Encode: standard mode targets the king destination (e1g1); Chess960
        // uses the king-captures-rook convention (e1h1).
        const Square enc_to = chess960_ ? rook_from : king_dest;
        moves.push_back(Move(king_sq, enc_to, KING, NO_PIECE, false, false, true));
    }
}

void Position::generate_pseudo_legal_moves(std::vector<Move>& moves) const {
    const Bitboard occ = occupied();
    const Bitboard my_pieces = color_bb[stm];
    const Bitboard enemy_pieces = color_bb[1 - stm];

    gen_pawn_moves(moves, my_pieces, enemy_pieces);

    Bitboard knights = piece_bb[KNIGHT] & my_pieces;
    while (knights) {
        const Square from = static_cast<Square>(Bitboards::lsb(knights));
        Bitboards::pop_lsb(knights);
        Bitboard targets = Bitboards::knight_attacks(from) & ~my_pieces;
        while (targets) {
            const Square to = static_cast<Square>(Bitboards::lsb(targets));
            Bitboards::pop_lsb(targets);
            const bool cap = enemy_pieces & Bitboards::square_bb(to);
            moves.push_back(Move(from, to, KNIGHT, NO_PIECE, cap));
        }
    }

    Bitboard bishops = piece_bb[BISHOP] & my_pieces;
    while (bishops) {
        const Square from = static_cast<Square>(Bitboards::lsb(bishops));
        Bitboards::pop_lsb(bishops);
        Bitboard targets = Bitboards::bishop_attacks(from, occ) & ~my_pieces;
        while (targets) {
            const Square to = static_cast<Square>(Bitboards::lsb(targets));
            Bitboards::pop_lsb(targets);
            const bool cap = enemy_pieces & Bitboards::square_bb(to);
            moves.push_back(Move(from, to, BISHOP, NO_PIECE, cap));
        }
    }

    Bitboard rooks = piece_bb[ROOK] & my_pieces;
    while (rooks) {
        const Square from = static_cast<Square>(Bitboards::lsb(rooks));
        Bitboards::pop_lsb(rooks);
        Bitboard targets = Bitboards::rook_attacks(from, occ) & ~my_pieces;
        while (targets) {
            const Square to = static_cast<Square>(Bitboards::lsb(targets));
            Bitboards::pop_lsb(targets);
            const bool cap = enemy_pieces & Bitboards::square_bb(to);
            moves.push_back(Move(from, to, ROOK, NO_PIECE, cap));
        }
    }

    Bitboard queens = piece_bb[QUEEN] & my_pieces;
    while (queens) {
        const Square from = static_cast<Square>(Bitboards::lsb(queens));
        Bitboards::pop_lsb(queens);
        Bitboard targets = Bitboards::queen_attacks(from, occ) & ~my_pieces;
        while (targets) {
            const Square to = static_cast<Square>(Bitboards::lsb(targets));
            Bitboards::pop_lsb(targets);
            const bool cap = enemy_pieces & Bitboards::square_bb(to);
            moves.push_back(Move(from, to, QUEEN, NO_PIECE, cap));
        }
    }

    Bitboard kings = piece_bb[KING] & my_pieces;
    while (kings) {
        const Square from = static_cast<Square>(Bitboards::lsb(kings));
        Bitboards::pop_lsb(kings);
        Bitboard targets = Bitboards::king_attacks(from) & ~my_pieces;
        while (targets) {
            const Square to = static_cast<Square>(Bitboards::lsb(targets));
            Bitboards::pop_lsb(targets);
            const bool cap = enemy_pieces & Bitboards::square_bb(to);
            moves.push_back(Move(from, to, KING, NO_PIECE, cap));
        }
    }

    gen_castling_moves(moves);
}

bool Position::is_square_attacked_on(Square s, Color attacking_color,
                                      const Bitboard (&pc)[6],
                                      const Bitboard (&col)[2]) const {
    const Bitboard occ = col[WHITE] | col[BLACK];
    const Bitboard by = col[attacking_color];

    if (Bitboards::pawn_attacks(s, static_cast<Color>(1 - attacking_color)) &
        pc[PAWN] & by)
        return true;
    if (Bitboards::knight_attacks(s) & pc[KNIGHT] & by) return true;
    if (Bitboards::bishop_attacks(s, occ) & (pc[BISHOP] | pc[QUEEN]) & by)
        return true;
    if (Bitboards::rook_attacks(s, occ) & (pc[ROOK] | pc[QUEEN]) & by)
        return true;
    if (Bitboards::king_attacks(s) & pc[KING] & by) return true;
    return false;
}

bool Position::is_in_check_on(Color c,
                               const Bitboard (&pc)[6],
                               const Bitboard (&col)[2]) const {
    const Bitboard kings = pc[KING] & col[c];
    if (!kings) return false;
    const Square king_sq = static_cast<Square>(Bitboards::lsb(kings));
    return is_square_attacked_on(king_sq, static_cast<Color>(1 - c), pc, col);
}

bool Position::move_is_legal(const Move& move) const {
    // Castling moves are fully validated during generation (king not in check,
    // and the king's path squares are unattacked), so they are always legal.
    if (move.is_castle()) return true;

    Bitboard lpc[6];
    Bitboard lcol[2];
    for (int i = 0; i < 6; i++) lpc[i] = piece_bb[i];
    for (int i = 0; i < 2; i++) lcol[i] = color_bb[i];

    const Color us = stm;
    const Square from = move.from();
    const Square to = move.to();

    // Remove the moving piece from its origin square.
    const Bitboard from_clr = ~Bitboards::square_bb(from);
    for (int i = 0; i < 6; i++) lpc[i] &= from_clr;
    for (int i = 0; i < 2; i++) lcol[i] &= from_clr;

    if (move.is_en_passant()) {
        const Square cap_sq =
            (us == WHITE) ? static_cast<Square>(to - 8) : static_cast<Square>(to + 8);
        const Bitboard cap_clr = ~Bitboards::square_bb(cap_sq);
        for (int i = 0; i < 6; i++) lpc[i] &= cap_clr;
        for (int i = 0; i < 2; i++) lcol[i] &= cap_clr;
    } else if (move.is_capture()) {
        const Bitboard to_clr = ~Bitboards::square_bb(to);
        for (int i = 0; i < 6; i++) lpc[i] &= to_clr;
        for (int i = 0; i < 2; i++) lcol[i] &= to_clr;
    }

    // Place the arriving piece (promotion or same piece type) at the destination.
    const PieceType arrive = move.is_promotion() ? move.promotion() : move.piece();
    lpc[arrive] |= Bitboards::square_bb(to);
    lcol[us] |= Bitboards::square_bb(to);

    return !is_in_check_on(us, lpc, lcol);
}

void Position::generate_legal_moves(std::vector<Move>& moves) const {
    std::vector<Move> pseudo_legal;
    pseudo_legal.reserve(64);
    generate_pseudo_legal_moves(pseudo_legal);

    for (const auto& move : pseudo_legal) {
        if (move_is_legal(move)) {
            moves.push_back(move);
        }
    }
}

Position::State Position::make_move(const Move& move) {
    // Snapshot reversible fields BEFORE mutating.
    State st;
    st.ep_square = en_passant_square;
    st.castling_rights = castling_rights;
    st.halfmove_clock = hm_clock;
    st.zkey = zkey_;

    const Square from = move.from();
    const Square to = move.to();
    const PieceType pt = move.piece();
    const Color us = stm;
    const Color them = static_cast<Color>(1 - us);
    const int us6 = us * 6;
    const int them6 = them * 6;
    const uint8_t old_cr = castling_rights;
    const Square old_ep = en_passant_square;

    const bool is_pawn = (pt == PAWN);
    const bool resets_clock = is_pawn || move.is_capture();

    uint64_t k = zkey_;

    // Identify the captured piece (type + square) before mutating the board.
    st.captured = NO_PIECE;
    st.captured_square = to;
    if (move.is_en_passant()) {
        st.captured_square =
            (us == WHITE) ? static_cast<Square>(to - 8) : static_cast<Square>(to + 8);
        st.captured = PAWN;
    } else if (move.is_capture()) {
        st.captured = static_cast<PieceType>(piece_on(to));
    }

    // Remove moving piece from origin.
    remove_piece(from);
    k ^= Bitboards::zb_piece[us6 + pt][from];

    // Remove captured piece.
    if (st.captured != NO_PIECE) {
        remove_piece(st.captured_square);
        k ^= Bitboards::zb_piece[them6 + st.captured][st.captured_square];
    }

    // Place the moving piece. Castling relocates both king and rook to their
    // fixed destinations (supports Chess960 where the king/rook start on any
    // file and the encoded `to` is the rook square).
    if (move.is_castle()) {
        Square rook_from, king_dest, rook_dest;
        if (!chess960_) {
            king_dest = to;
            if (to == G1) { rook_from = H1; rook_dest = F1; }
            else if (to == C1) { rook_from = A1; rook_dest = D1; }
            else if (to == G8) { rook_from = H8; rook_dest = F8; }
            else { rook_from = A8; rook_dest = D8; }
        } else {
            rook_from = to;  // king-captures-rook encoding
            const int back = (us == WHITE) ? 0 : 7;
            const bool kingside = Bitboards::file(rook_from) > Bitboards::file(from);
            king_dest = Bitboards::make_square(kingside ? 6 : 2, back);
            rook_dest = Bitboards::make_square(kingside ? 5 : 3, back);
        }
        remove_piece(rook_from);
        place_piece(KING, king_dest, us);
        place_piece(ROOK, rook_dest, us);
        k ^= Bitboards::zb_piece[us6 + KING][king_dest];
        k ^= Bitboards::zb_piece[us6 + ROOK][rook_from];
        k ^= Bitboards::zb_piece[us6 + ROOK][rook_dest];
    } else {
        const PieceType arrive = move.is_promotion() ? move.promotion() : pt;
        place_piece(arrive, to, us);
        k ^= Bitboards::zb_piece[us6 + arrive][to];
    }

    // Update castling rights: king moving clears both; a rook leaving or being
    // captured on its castling square clears that right.
    if (pt == KING) {
        if (us == WHITE) castling_rights &= ~(WHITE_OO | WHITE_OOO);
        else castling_rights &= ~(BLACK_OO | BLACK_OOO);
    }
    auto touch_square = [&](Square s) {
        for (int i = 0; i < 4; ++i) {
            if (castle_rook_[i] == s) castling_rights &= ~static_cast<uint8_t>(1 << i);
        }
    };
    touch_square(from);
    touch_square(to);

    // Fold castling-right changes into the key (zb_castle index order KQkq).
    const uint8_t cr_changed = old_cr ^ castling_rights;
    if (cr_changed & WHITE_OO) k ^= Bitboards::zb_castle[0];
    if (cr_changed & WHITE_OOO) k ^= Bitboards::zb_castle[1];
    if (cr_changed & BLACK_OO) k ^= Bitboards::zb_castle[2];
    if (cr_changed & BLACK_OOO) k ^= Bitboards::zb_castle[3];

    // Remove old en-passant file from the key.
    if (old_ep != NO_SQUARE) {
        k ^= Bitboards::zb_ep_file[Bitboards::file(old_ep)];
    }
    // Set / clear en-passant square and fold in the new file.
    if (move.is_double_push()) {
        en_passant_square =
            (us == WHITE) ? static_cast<Square>(from + 8) : static_cast<Square>(from - 8);
        k ^= Bitboards::zb_ep_file[Bitboards::file(en_passant_square)];
    } else {
        en_passant_square = NO_SQUARE;
    }

    // Side to move toggles every move.
    k ^= Bitboards::zb_black_to_move;

    hm_clock = resets_clock ? 0 : hm_clock + 1;
    if (us == BLACK) fm_number++;
    stm = them;

    zkey_ = k;
    rep_history.push_back(zkey_);

    return st;
}

void Position::unmake_move(const Move& move, const State& st) {
    if (!rep_history.empty()) rep_history.pop_back();

    // Restore side to move; `us` is the side that made the move.
    stm = static_cast<Color>(1 - stm);
    const Color us = stm;
    const Color them = static_cast<Color>(1 - us);

    // Fullmove number was incremented when BLACK moved.
    if (us == BLACK) fm_number--;

    // Restore reversible scalars and Zobrist key.
    en_passant_square = st.ep_square;
    castling_rights = st.castling_rights;
    hm_clock = st.halfmove_clock;
    zkey_ = st.zkey;

    const Square from = move.from();
    const Square to = move.to();
    const PieceType pt = move.piece();

    if (move.is_castle()) {
        // Determine king_dest and rook positions so we can reverse them.
        Square rook_from, king_dest, rook_dest;
        if (!chess960_) {
            king_dest = to;
            if (to == G1) { rook_from = H1; rook_dest = F1; }
            else if (to == C1) { rook_from = A1; rook_dest = D1; }
            else if (to == G8) { rook_from = H8; rook_dest = F8; }
            else { rook_from = A8; rook_dest = D8; }
        } else {
            rook_from = to;  // king-captures-rook encoding
            const int back = (us == WHITE) ? 0 : 7;
            const bool kingside = Bitboards::file(rook_from) > Bitboards::file(from);
            king_dest = Bitboards::make_square(kingside ? 6 : 2, back);
            rook_dest = Bitboards::make_square(kingside ? 5 : 3, back);
        }
        remove_piece(king_dest);
        remove_piece(rook_dest);
        place_piece(KING, from, us);
        place_piece(ROOK, rook_from, us);
    } else {
        // Remove the piece that arrived at `to` (may be a promoted piece).
        remove_piece(to);
        // Restore the original moving piece at `from`.
        place_piece(pt, from, us);
        // Restore any captured piece.
        if (st.captured != NO_PIECE) {
            place_piece(st.captured, st.captured_square, them);
        }
    }
}

bool Position::is_in_check(Color c) const {
    const Bitboard kings = piece_bb[KING] & color_bb[c];
    if (!kings) return false;
    const Square king_sq = static_cast<Square>(Bitboards::lsb(kings));
    return is_square_attacked(king_sq, static_cast<Color>(1 - c));
}

bool Position::is_check() const { return is_in_check(stm); }

bool Position::is_checkmate() const {
    if (!is_check()) return false;
    std::vector<Move> moves;
    generate_legal_moves(moves);
    return moves.empty();
}

bool Position::is_stalemate() const {
    if (is_check()) return false;
    std::vector<Move> moves;
    generate_legal_moves(moves);
    return moves.empty();
}

bool Position::is_square_attacked(Square s, Color attacking_color) const {
    const Bitboard occ = occupied();
    const Bitboard by = color_bb[attacking_color];

    if (Bitboards::pawn_attacks(s, static_cast<Color>(1 - attacking_color)) &
        piece_bb[PAWN] & by)
        return true;
    if (Bitboards::knight_attacks(s) & piece_bb[KNIGHT] & by) return true;
    if (Bitboards::bishop_attacks(s, occ) & (piece_bb[BISHOP] | piece_bb[QUEEN]) & by)
        return true;
    if (Bitboards::rook_attacks(s, occ) & (piece_bb[ROOK] | piece_bb[QUEEN]) & by)
        return true;
    if (Bitboards::king_attacks(s) & piece_bb[KING] & by) return true;
    return false;
}

bool Position::is_insufficient_material() const {
    // Any pawn, rook or queen means sufficient material.
    if (piece_bb[PAWN] | piece_bb[ROOK] | piece_bb[QUEEN]) return false;

    const int wn = Bitboards::popcount(pieces(WHITE, KNIGHT));
    const int bn = Bitboards::popcount(pieces(BLACK, KNIGHT));
    const int wb = Bitboards::popcount(pieces(WHITE, BISHOP));
    const int bb = Bitboards::popcount(pieces(BLACK, BISHOP));
    const int minors = wn + bn + wb + bb;

    // K vs K, K+minor vs K.
    if (minors <= 1) return true;

    // K+B vs K+B with bishops on the same color complex is a draw; but to be
    // safe we only claim the universally-true cases (<=1 minor). Two knights
    // vs lone king is also generally drawn but not forced; treat as sufficient.
    return false;
}

bool Position::is_repetition(int count) const {
    if (rep_history.size() < 5) return count <= 1;
    int seen = 1;  // current position
    const uint64_t key = zkey_;
    const int last = static_cast<int>(rep_history.size()) - 1;
    // Positions with the same key recur every 2 plies; bounded by halfmove clock.
    const int limit = std::min(hm_clock, last);
    for (int i = 2; i <= limit; i += 2) {
        if (rep_history[last - i] == key) {
            ++seen;
            if (seen >= count) return true;
        }
    }
    return seen >= count;
}

bool Position::is_draw() const {
    if (hm_clock >= 100) return true;
    if (is_repetition(3)) return true;
    if (is_insufficient_material()) return true;
    return false;
}
