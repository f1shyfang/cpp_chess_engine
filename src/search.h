#pragma once

#include "position.h"
#include <unordered_map>

constexpr int INF = 1000000;
constexpr int MATE_SCORE = 50000;

struct TranspositionEntry {
    uint64_t key;
    int depth;
    int score;
    uint8_t flag;  // 0=exact, 1=lower bound, 2=upper bound
};

class Search {
public:
    Search();
    
    int search(Position& pos, int depth);
    Move search_best_move(Position& pos, int depth);
    
    int64_t nodes_searched() const { return node_count; }
    void reset_stats();
    
private:
    std::unordered_map<uint64_t, TranspositionEntry> tt;
    int64_t node_count;
    
    int negamax(Position& pos, int depth, int alpha, int beta);
    int quiescence(Position& pos, int alpha, int beta, int depth = 0);
    
    static constexpr int MAX_QUIESCENCE_DEPTH = 50;
    
    uint64_t get_hash(const Position& pos) const;
    void store_hash(const Position& pos, int depth, int score, uint8_t flag);
    TranspositionEntry* lookup_hash(const Position& pos, int depth) const;
    
    Move find_best_move(Position& pos, int depth);
};
