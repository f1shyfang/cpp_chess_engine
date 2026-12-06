#pragma once

#include "bitboard.h"
#include "move.h"
#include <cstdint>
#include <vector>

struct UciGoParams {
    bool ponder = false;
    bool infinite = false;
    int depth_cap = 0;
    int movetime_ms = 0;
    int64_t nodes_limit = 0;
    int mate_limit = 0;
    int movestogo = 0;
    int wtime = 0;
    int btime = 0;
    int winc = 0;
    int binc = 0;
    std::vector<Move> search_moves;
};

// Returns the time budget (ms) for the current move given clock state.
int allocate_time_ms(int wtime, int btime, int winc, int binc, int movestogo,
                     Color stm, int overhead);

// Returns true if the search should run until an explicit stop signal,
// based on the go parameters and whether the ponder option is enabled.
bool is_infinite_search(const UciGoParams& gp, bool ponder_option);
