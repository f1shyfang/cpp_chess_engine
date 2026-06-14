#pragma once

#include "position.h"
#include <atomic>
#include <chrono>
#include <cstdint>
#include <utility>
#include <vector>

constexpr int INF = 1000000;
constexpr int MATE_SCORE = 50000;

// Logical (unpacked) transposition-table record returned by probe_tt.
struct TranspositionEntry {
    uint64_t key = 0;
    int32_t score = 0;
    int16_t depth = 0;
    uint8_t flag = 0;  // 0=exact, 1=lower bound, 2=upper bound
    uint8_t gen = 0;
    uint32_t best_mv = 0;
};

// Physical slot using Hyatt's lockless XOR trick: `key` stores realKey ^ data,
// so a torn read in the parallel path fails the (key ^ data == realKey) check
// and is safely ignored.
struct TTSlot {
    uint64_t key = 0;
    uint64_t data = 0;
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

    // Optional hard wall-clock deadline; when reached, the search aborts and
    // raises the stop flag. Pass <= 0 to disable.
    void set_deadline_ms(int64_t ms_from_now);
    void clear_deadline();

    void set_threads(int n);
    int threads() const { return thread_count_; }

    // Follow transposition-table best moves from `pos` to build a principal
    // variation (bounded length, with cycle detection).
    std::vector<Move> extract_pv(Position pos, int max_len) const;

    // Static Exchange Evaluation of a capture (exposed for testing).
    int see_value(const Position& pos, const Move& m) const;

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
    std::vector<TTSlot> tt_;
    size_t tt_mask_ = 0;
    uint8_t tt_gen_ = 0;
    std::atomic<int64_t> node_count{0};
    std::atomic<int> seldepth_peak_{0};
    int thread_count_ = 1;

    std::atomic<bool>* uci_stop_ = nullptr;
    int64_t max_nodes_ = -1;
    bool has_deadline_ = false;
    std::chrono::steady_clock::time_point deadline_{};

    inline bool out_of_time(int64_t n) {
        if (max_nodes_ >= 0 && n >= max_nodes_) return true;
        if ((n & 2047) == 0) {
            if (uci_stop_ && uci_stop_->load(std::memory_order_relaxed)) return true;
            if (has_deadline_ && std::chrono::steady_clock::now() >= deadline_) {
                if (uci_stop_) uci_stop_->store(true, std::memory_order_relaxed);
                return true;
            }
        }
        return false;
    }

    Move killers_[128][2]{};
    int history_[2][64][64]{};
    Move counter_[64][64]{};            // counter-move heuristic, keyed by previous move
    Move last_made_[256]{};             // move played to reach the node at each ply
    int capture_history_[6][64][6]{};   // [attacker pt][to][victim pt]
    int eval_stack_[256]{};
    uint32_t excluded_[256]{};           // move excluded during a singular search, per ply
    int lmr_[64][64]{};
    void init_reductions();

    int futility_margin_pct_{100};
    int futility_history_exempt_{2800};
    int qs_see_prune_min_depth_{3};

    int negamax(Position& pos, int depth, int alpha, int beta, int ply, bool can_null, bool allow_iid);
    int quiescence(Position& pos, int alpha, int beta, int qs_depth, int base_ply);

    void bump_seldepth(int v);
    void reset_seldepth();

    static constexpr int MAX_QUIESCENCE_DEPTH = 50;

    uint64_t get_hash(const Position& pos) const;
    void store_hash(const Position& pos, int depth, int score, uint8_t flag, uint32_t best_mv);
    bool probe_tt(const Position& pos, int min_depth, TranspositionEntry* out) const;

    void update_killers(int ply, const Move& m);
    void update_history(Color side, const Move& m, int bonus);
    void update_capture_history(const Position& pos, const Move& m, int bonus);

    void order_moves(const Position& pos, std::vector<Move>& moves, int ply, const Move* tt_hint,
                     const Move* counter) const;

    bool qs_prune_capture_see(const Position& pos, const Move& m, int qs_depth) const;

    Move find_best_move(Position& pos, int depth);
};
