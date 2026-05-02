#include "position.h"
#include <sstream>
#include <cctype>

Position::Position() : stm(WHITE), hm_clock(0), fm_number(1), en_passant_square(NO_SQUARE), castling_rights(0x0F), zkey_(0) {
    for (int i = 0; i < 6; i++) piece_bb[i] = 0;
    for (int i = 0; i < 2; i++) color_bb[i] = 0;
}

void Position::place_piece(PieceType pt, Square s, Color c) {
    piece_bb[pt] |= Bitboards::square_bb(s);
    color_bb[c] |= Bitboards::square_bb(s);
}

void Position::remove_piece(Square s) {
    for (int i = 0; i < 6; i++) {
        piece_bb[i] &= ~Bitboards::square_bb(s);
    }
    for (int i = 0; i < 2; i++) {
        color_bb[i] &= ~Bitboards::square_bb(s);
    }
}

int Position::piece_on(Square s) const {
    for (int i = 0; i < 6; i++) {
        if (piece_bb[i] & Bitboards::square_bb(s)) {
            return i;
        }
    }
    return NO_PIECE;
}

void Position::set_fen(const std::string& fen) {
    // Simple FEN parser
    std::istringstream ss(fen);
    std::string board_str, side_str, castling_str, en_passant_str;
    
    ss >> board_str >> side_str >> castling_str >> en_passant_str;
    
    // Clear board
    for (int i = 0; i < 6; i++) piece_bb[i] = 0;
    for (int i = 0; i < 2; i++) color_bb[i] = 0;
    
    // Parse board
    int sq = 56;
    for (char c : board_str) {
        if (c == '/') {
            sq -= 16;
        } else if (std::isdigit(c)) {
            sq += (c - '0');
        } else {
            Color color = std::isupper(c) ? WHITE : BLACK;
            PieceType pt;
            switch (std::tolower(c)) {
                case 'p': pt = PAWN; break;
                case 'n': pt = KNIGHT; break;
                case 'b': pt = BISHOP; break;
                case 'r': pt = ROOK; break;
                case 'q': pt = QUEEN; break;
                case 'k': pt = KING; break;
                default: continue;
            }
            place_piece(pt, static_cast<Square>(sq), color);
            sq++;
        }
    }
    
    stm = (side_str == "w") ? WHITE : BLACK;
    
    // Parse castling rights
    castling_rights = 0;
    if (castling_str != "-") {
        if (castling_str.find('K') != std::string::npos) castling_rights |= 1;
        if (castling_str.find('Q') != std::string::npos) castling_rights |= 2;
        if (castling_str.find('k') != std::string::npos) castling_rights |= 4;
        if (castling_str.find('q') != std::string::npos) castling_rights |= 8;
    }
    
    // Parse en passant
    if (en_passant_str != "-") {
        int file = en_passant_str[0] - 'a';
        int rank = en_passant_str[1] - '1';
        en_passant_square = Bitboards::make_square(file, rank);
    } else {
        en_passant_square = NO_SQUARE;
    }
    
    hm_clock = 0;
    fm_number = 1;
    std::string hm_str, fm_str;
    if (ss >> hm_str) {
        hm_clock = std::stoi(hm_str);
    }
    if (ss >> fm_str) {
        fm_number = std::stoi(fm_str);
    }

    null_stack_.clear();
    rebuild_zobrist();
}

void Position::rebuild_zobrist() {
    uint64_t k = 0;
    for (int sq = 0; sq < 64; ++sq) {
        const Square s = static_cast<Square>(sq);
        const Bitboard bb = Bitboards::square_bb(s);
        const int pt = piece_on(s);
        if (pt == NO_PIECE) {
            continue;
        }
        Color c = NO_COLOR;
        if (color_bb[WHITE] & bb) {
            c = WHITE;
        } else if (color_bb[BLACK] & bb) {
            c = BLACK;
        } else {
            continue;
        }
        const int idx = c * 6 + pt;
        k ^= Bitboards::zb_piece[idx][s];
    }
    if (castling_rights & 1) {
        k ^= Bitboards::zb_castle[0];
    }
    if (castling_rights & 2) {
        k ^= Bitboards::zb_castle[1];
    }
    if (castling_rights & 4) {
        k ^= Bitboards::zb_castle[2];
    }
    if (castling_rights & 8) {
        k ^= Bitboards::zb_castle[3];
    }
    if (en_passant_square != NO_SQUARE) {
        k ^= Bitboards::zb_ep_file[Bitboards::file(en_passant_square)];
    }
    if (stm == BLACK) {
        k ^= Bitboards::zb_black_to_move;
    }
    zkey_ = k;
}

void Position::null_move() {
    NullSnap snap;
    snap.stm = stm;
    snap.ep = en_passant_square;
    snap.cr = castling_rights;
    snap.hm_clock = hm_clock;
    snap.fm_number = fm_number;
    null_stack_.push_back(snap);
    en_passant_square = NO_SQUARE;
    stm = static_cast<Color>(1 - stm);
    rebuild_zobrist();
}

void Position::unnul_move() {
    if (null_stack_.empty()) {
        return;
    }
    const NullSnap snap = null_stack_.back();
    null_stack_.pop_back();
    stm = snap.stm;
    en_passant_square = snap.ep;
    castling_rights = snap.cr;
    hm_clock = snap.hm_clock;
    fm_number = snap.fm_number;
    rebuild_zobrist();
}

void Position::generate_pseudo_legal_moves(std::vector<Move>& moves) const {
    Bitboard occ = occupied();
    Bitboard empty_sq = empty();
    
    Bitboard my_pieces = color_bb[stm];
    Bitboard enemy_pieces = color_bb[1 - stm];
    
    // Generate pawn moves
    Bitboard pawns = piece_bb[PAWN] & my_pieces;
    while (pawns) {
        Square from = static_cast<Square>(Bitboards::lsb(pawns));
        Bitboards::pop_lsb(pawns);
        
        // Single push
        if (stm == WHITE) {
            Square to = static_cast<Square>(from + 8);
            if (to <= H8 && (empty_sq & Bitboards::square_bb(to))) {
                moves.push_back(Move(from, to, PAWN));
                
                // Double push from rank 2
                if (Bitboards::rank(from) == 1) {
                    Square double_to = static_cast<Square>(from + 16);
                    if ((empty_sq & Bitboards::square_bb(double_to))) {
                        moves.push_back(Move(from, double_to, PAWN));
                    }
                }
            }
        } else {
            Square to = static_cast<Square>(from - 8);
            if (to >= A1 && (empty_sq & Bitboards::square_bb(to))) {
                moves.push_back(Move(from, to, PAWN));
                
                // Double push from rank 7
                if (Bitboards::rank(from) == 6) {
                    Square double_to = static_cast<Square>(from - 16);
                    if ((empty_sq & Bitboards::square_bb(double_to))) {
                        moves.push_back(Move(from, double_to, PAWN));
                    }
                }
            }
        }
        
        // Captures
        Bitboard pawn_attacks = Bitboards::pawn_attacks(from, stm);
        Bitboard captures = pawn_attacks & enemy_pieces;
        while (captures) {
            Square to = static_cast<Square>(Bitboards::lsb(captures));
            Bitboards::pop_lsb(captures);
            moves.push_back(Move(from, to, PAWN, NO_PIECE, true));
        }
    }
    
    // Generate knight moves
    Bitboard knights = piece_bb[KNIGHT] & my_pieces;
    while (knights) {
        Square from = static_cast<Square>(Bitboards::lsb(knights));
        Bitboards::pop_lsb(knights);
        
        Bitboard targets = Bitboards::knight_attacks(from) & ~my_pieces;
        while (targets) {
            Square to = static_cast<Square>(Bitboards::lsb(targets));
            Bitboards::pop_lsb(targets);
            bool capture = enemy_pieces & Bitboards::square_bb(to);
            moves.push_back(Move(from, to, KNIGHT, NO_PIECE, capture));
        }
    }
    
    // Generate bishop moves
    Bitboard bishops = piece_bb[BISHOP] & my_pieces;
    while (bishops) {
        Square from = static_cast<Square>(Bitboards::lsb(bishops));
        Bitboards::pop_lsb(bishops);
        
        Bitboard targets = Bitboards::bishop_attacks(from, occ) & ~my_pieces;
        while (targets) {
            Square to = static_cast<Square>(Bitboards::lsb(targets));
            Bitboards::pop_lsb(targets);
            bool capture = enemy_pieces & Bitboards::square_bb(to);
            moves.push_back(Move(from, to, BISHOP, NO_PIECE, capture));
        }
    }
    
    // Generate rook moves
    Bitboard rooks = piece_bb[ROOK] & my_pieces;
    while (rooks) {
        Square from = static_cast<Square>(Bitboards::lsb(rooks));
        Bitboards::pop_lsb(rooks);
        
        Bitboard targets = Bitboards::rook_attacks(from, occ) & ~my_pieces;
        while (targets) {
            Square to = static_cast<Square>(Bitboards::lsb(targets));
            Bitboards::pop_lsb(targets);
            bool capture = enemy_pieces & Bitboards::square_bb(to);
            moves.push_back(Move(from, to, ROOK, NO_PIECE, capture));
        }
    }
    
    // Generate queen moves
    Bitboard queens = piece_bb[QUEEN] & my_pieces;
    while (queens) {
        Square from = static_cast<Square>(Bitboards::lsb(queens));
        Bitboards::pop_lsb(queens);
        
        Bitboard targets = Bitboards::queen_attacks(from, occ) & ~my_pieces;
        while (targets) {
            Square to = static_cast<Square>(Bitboards::lsb(targets));
            Bitboards::pop_lsb(targets);
            bool capture = enemy_pieces & Bitboards::square_bb(to);
            moves.push_back(Move(from, to, QUEEN, NO_PIECE, capture));
        }
    }
    
    // Generate king moves
    Bitboard kings = piece_bb[KING] & my_pieces;
    while (kings) {
        Square from = static_cast<Square>(Bitboards::lsb(kings));
        Bitboards::pop_lsb(kings);
        
        Bitboard targets = Bitboards::king_attacks(from) & ~my_pieces;
        while (targets) {
            Square to = static_cast<Square>(Bitboards::lsb(targets));
            Bitboards::pop_lsb(targets);
            bool capture = enemy_pieces & Bitboards::square_bb(to);
            moves.push_back(Move(from, to, KING, NO_PIECE, capture));
        }
    }
}

void Position::generate_legal_moves(std::vector<Move>& moves) const {
    std::vector<Move> pseudo_legal;
    generate_pseudo_legal_moves(pseudo_legal);
    
    Color original_stm = stm;
    for (const auto& move : pseudo_legal) {
        Position test_pos = *this;
        test_pos.make_move(move);
        // Check if the side that just moved left their king in check
        if (!test_pos.is_in_check(original_stm)) {
            moves.push_back(move);
        }
    }
}

void Position::make_move(const Move& move) {
    State state;
    for (int i = 0; i < 6; i++) state.piece_bb[i] = piece_bb[i];
    for (int i = 0; i < 2; i++) state.color_bb[i] = color_bb[i];
    state.en_passant_square = en_passant_square;
    state.castling_rights = castling_rights;
    state.halfmove_clock = hm_clock;
    history.push_back(state);
    
    Square from = move.from();
    Square to = move.to();
    
    if (move.is_capture()) {
        remove_piece(to);
    }
    
    piece_bb[move.piece()] &= ~Bitboards::square_bb(from);
    piece_bb[move.piece()] |= Bitboards::square_bb(to);
    color_bb[stm] &= ~Bitboards::square_bb(from);
    color_bb[stm] |= Bitboards::square_bb(to);
    
    hm_clock = move.is_capture() || move.piece() == PAWN ? 0 : hm_clock + 1;
    stm = static_cast<Color>(1 - stm);
    if (stm == WHITE) fm_number++;
    rebuild_zobrist();
}

void Position::unmake_move(const Move& move) {
    if (history.empty()) return;
    
    State state = history.back();
    history.pop_back();
    
    for (int i = 0; i < 6; i++) piece_bb[i] = state.piece_bb[i];
    for (int i = 0; i < 2; i++) color_bb[i] = state.color_bb[i];
    en_passant_square = state.en_passant_square;
    castling_rights = state.castling_rights;
    hm_clock = state.halfmove_clock;
    
    stm = static_cast<Color>(1 - stm);
    if (stm == WHITE) fm_number--;
    rebuild_zobrist();
}

bool Position::is_in_check(Color c) const {
    Square king_sq = NO_SQUARE;
    Bitboard kings = piece_bb[KING] & color_bb[c];
    if (kings) {
        king_sq = static_cast<Square>(Bitboards::lsb(kings));
    }
    
    if (king_sq == NO_SQUARE) return false;
    return is_square_attacked(king_sq, static_cast<Color>(1 - c));
}

bool Position::is_check() const {
    return is_in_check(stm);
}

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
    Bitboard occ = occupied();
    
    Bitboard pawn_attacks = Bitboards::pawn_attacks(s, static_cast<Color>(1 - attacking_color));
    if (pawn_attacks & piece_bb[PAWN] & color_bb[attacking_color]) return true;
    
    if (Bitboards::knight_attacks(s) & piece_bb[KNIGHT] & color_bb[attacking_color]) return true;
    
    if (Bitboards::bishop_attacks(s, occ) & (piece_bb[BISHOP] | piece_bb[QUEEN]) & color_bb[attacking_color]) return true;
    
    if (Bitboards::rook_attacks(s, occ) & (piece_bb[ROOK] | piece_bb[QUEEN]) & color_bb[attacking_color]) return true;
    
    if (Bitboards::king_attacks(s) & piece_bb[KING] & color_bb[attacking_color]) return true;
    
    return false;
}

std::string Position::get_fen() const {
    std::string fen;
    // TODO: Implement FEN generation
    return fen;
}
