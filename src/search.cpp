#include "search.h"
#include "evaluation.h"
#include <algorithm>

Search::Search() : node_count(0) {}

void Search::reset_stats() {
    node_count = 0;
}

int Search::search(Position& pos, int depth) {
    node_count = 0;
    return negamax(pos, depth, -INF, INF);
}

Move Search::search_best_move(Position& pos, int depth) {
    node_count = 0;
    return find_best_move(pos, depth);
}

int Search::negamax(Position& pos, int depth, int alpha, int beta) {
    node_count++;
    
    if (depth == 0) {
        return quiescence(pos, alpha, beta, 0);
    }
    
    // Check for checkmate/stalemate
    std::vector<Move> legal_moves;
    pos.generate_legal_moves(legal_moves);
    
    if (legal_moves.empty()) {
        if (pos.is_check()) {
            return -MATE_SCORE + (depth / 2);
        } else {
            return 0;
        }
    }
    
    int best_score = -INF;
    
    for (const auto& move : legal_moves) {
        pos.make_move(move);
        int score = -negamax(pos, depth - 1, -beta, -alpha);
        pos.unmake_move(move);
        
        best_score = std::max(best_score, score);
        alpha = std::max(alpha, score);
        
        if (alpha >= beta) {
            break;
        }
    }
    
    return best_score;
}

int Search::quiescence(Position& pos, int alpha, int beta, int depth) {
    int stand_pat = Evaluation::evaluate(pos);
    
    if (stand_pat >= beta) {
        return beta;
    }
    
    if (alpha < stand_pat) {
        alpha = stand_pat;
    }
    
    if (depth >= MAX_QUIESCENCE_DEPTH) {
        return alpha;
    }
    
    std::vector<Move> moves;
    pos.generate_pseudo_legal_moves(moves);
    
    for (const auto& move : moves) {
        if (!move.is_capture()) continue;
        
        pos.make_move(move);
        bool legal = !pos.is_in_check(static_cast<Color>(1 - pos.side_to_move()));
        
        if (legal) {
            int score = -quiescence(pos, -beta, -alpha, depth + 1);
            pos.unmake_move(move);
            
            if (score >= beta) {
                return beta;
            }
            
            if (score > alpha) {
                alpha = score;
            }
        } else {
            pos.unmake_move(move);
        }
    }
    
    return alpha;
}

uint64_t Search::get_hash(const Position& pos) const {
    // Simple hash (would be Zobrist in production)
    uint64_t hash = 0;
    for (int pt = 0; pt < 6; pt++) {
        Bitboard bb = pos.pieces(static_cast<PieceType>(pt));
        hash ^= bb;
    }
    return hash;
}

void Search::store_hash(const Position& pos, int depth, int score, uint8_t flag) {
    uint64_t key = get_hash(pos);
    tt[key] = {key, depth, score, flag};
}

TranspositionEntry* Search::lookup_hash(const Position& pos, int depth) const {
    uint64_t key = get_hash(pos);
    auto it = tt.find(key);
    if (it != tt.end() && it->second.depth >= depth) {
        return const_cast<TranspositionEntry*>(&it->second);
    }
    return nullptr;
}

Move Search::find_best_move(Position& pos, int depth) {
    std::vector<Move> legal_moves;
    pos.generate_legal_moves(legal_moves);
    
    if (legal_moves.empty()) {
        return Move();
    }
    
    Move best_move = legal_moves[0];
    int best_score = -INF;
    
    for (const auto& move : legal_moves) {
        pos.make_move(move);
        int score = -negamax(pos, depth - 1, -INF, INF);
        pos.unmake_move(move);
        
        if (score > best_score) {
            best_score = score;
            best_move = move;
        }
    }
    
    return best_move;
}
