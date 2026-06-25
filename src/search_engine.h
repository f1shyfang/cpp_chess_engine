#pragma once

#include "book.h"
#include "position.h"
#include "search.h"
#include "time_manager.h"
#include "uci_options.h"
#include <atomic>
#include <functional>
#include <string>

// SearchEngine owns the Search object and OpeningBook, and drives the
// iterative-deepening loop. UCI owns Position + UciOptions and controls
// the worker thread lifecycle and I/O.
class SearchEngine {
public:
    // Bind to a UciOptions instance owned by UCI. The pointer must remain
    // valid for the lifetime of this SearchEngine (UCI outlives it).
    void bind_options(const UciOptions* opts) { options_ = opts; }

    // Called on ucinewgame: reset TT, heuristics, reload book.
    void new_game();

    // Run the iterative-deepening driver. Emits UCI info lines and the final
    // bestmove line via the out callback. stop and ponder_hit are the atomics
    // owned by UCI.
    void go(Position start, UciGoParams params,
            std::atomic<bool>& stop, std::atomic<bool>& ponder_hit,
            const std::function<void(const std::string&)>& out);

    // Accessors for handle_setoption side effects in UCI.
    Search& search() { return engine_; }
    OpeningBook& book() { return book_; }

private:
    Search engine_;
    OpeningBook book_;
    const UciOptions* options_ = nullptr;
};
