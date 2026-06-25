#include "time_manager.h"
#include <climits>

int allocate_time_ms(int wtime, int btime, int winc, int binc, int movestogo,
                     Color stm, int overhead) {
    const int time = stm == WHITE ? wtime : btime;
    const int inc = stm == WHITE ? winc : binc;
    if (time <= 0) {
        return 0;
    }
    // Estimate moves remaining; use the supplied movestogo or a sudden-death
    // heuristic.
    const int mtg = movestogo > 0 ? movestogo : 30;
    int64_t budget = static_cast<int64_t>(time) / mtg + static_cast<int64_t>(inc) * 3 / 4;
    // Never commit more than ~80% of the remaining clock to one move.
    const int64_t cap = static_cast<int64_t>(time) * 4 / 5;
    if (budget > cap) {
        budget = cap;
    }
    budget -= overhead;
    if (budget < 1) {
        budget = 1;
    }
    if (budget > INT_MAX) {
        budget = INT_MAX;
    }
    return static_cast<int>(budget);
}

bool is_infinite_search(const UciGoParams& gp, bool ponder_option) {
    if (gp.infinite) {
        return true;
    }
    if (gp.ponder && ponder_option &&
        gp.movetime_ms == 0 && gp.depth_cap == 0 &&
        gp.nodes_limit == 0 && gp.mate_limit == 0) {
        return true;
    }
    return false;
}
