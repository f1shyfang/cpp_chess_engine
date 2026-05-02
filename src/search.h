#pragma once

#include "position.h"
#include <atomic>
#include <cstdint>
#include <shared_mutex>
#include <unordered_map>
#include <utility>
#include <vector>

constexpr int INF = 1000000;
constexpr int MATE_SCORE = 50000;

struct TranspositionEntry {
    uint64_t key;
    int depth;
    int score;
    uint8_t flag;  // 0=exact, 1=lower bound, 2=upper bound
    uint16_t best_mv = 0;
};

class Search {
public:
    Search();

    int search(Position& pos, int depth);
    Move search_best_move(Position& pos, int depth);
    std::pair<Move, int> root_search(Position& pos, int depth);
    std::pair<Move, int> root_search(Position& pos, int depth, const std::vector<Move>* restrict_moves,
                                     std::vector<std::pair<Move, int>>* multipv_out, int multipv_count,
                                     int root_alpha = -INF, int root_beta = INF,
                                     const Move* prev_iteration_best = nullptr);
    void clear_tt();
    void clear_heuristics();
    void resize_hash_mb(int megabytes);

    void set_uci_limits(std::atomic<bool>* stop_flag, int64_t max_nodes);
    void clear_uci_limits();

    void set_threads(int n);
    int threads() const { return thread_count_; }

    int64_t nodes_searched() const;
    void reset_stats();
    int hashfull_permille() const;
    int seldepth_peak() const { return seldepth_peak_.load(std::memory_order_relaxed); }

    void set_futility_margin_pct(int pct);
    void set_futility_history_exempt(int v);
    void set_qs_see_prune_min_depth(int d);

    int futility_margin_pct() const { return futility_margin_pct_; }
    int futility_history_exempt() const { return futility_history_exempt_; }
    int qs_see_prune_min_depth() const { return qs_see_prune_min_depth_; }

private:
    std::unordered_map<uint64_t, TranspositionEntry> tt;
    mutable std::shared_mutex tt_mutex;
    std::atomic<int64_t> node_count{0};
    std::atomic<int> seldepth_peak_{0};
    int thread_count_ = 1;

    std::atomic<bool>* uci_stop_ = nullptr;
    int64_t max_nodes_ = -1;

    Move killers_[128][2]{};
    int history_[2][64][64]{};

    int futility_margin_pct_{100};
    int futility_history_exempt_{2800};
    int qs_see_prune_min_depth_{3};

    int negamax(Position& pos, int depth, int alpha, int beta, int ply, bool can_null, bool allow_iid);
    int quiescence(Position& pos, int alpha, int beta, int qs_depth, int base_ply);

    void bump_seldepth(int v);
    void reset_seldepth();

    static constexpr int MAX_QUIESCENCE_DEPTH = 50;

    uint64_t get_hash(const Position& pos) const;
    void store_hash(const Position& pos, int depth, int score, uint8_t flag, uint16_t best_mv);
    bool probe_tt(const Position& pos, int min_depth, TranspositionEntry* out) const;

    void update_killers(int ply, const Move& m);
    void update_history(Color side, const Move& m, int bonus);

    void order_moves(const Position& pos, std::vector<Move>& moves, int ply, const Move* tt_hint) const;

    bool qs_prune_capture_see(const Position& pos, const Move& m, int qs_depth) const;

    Move find_best_move(Position& pos, int depth);
};
