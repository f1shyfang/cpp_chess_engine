#pragma once

#include <functional>
#include <string>

// The effect returned by UciOptions::apply so that UCI can push the
// corresponding side effect to Search / Position / OpeningBook without
// UciOptions having to depend on those classes.
enum class OptionEffect {
    None,           // value stored; no subsystem call needed
    Hash,           // call engine.resize_hash_mb(options.hash)
    Threads,        // call engine.set_threads(options.threads)
    ClearHash,      // call engine.clear_tt()
    Chess960,       // call pos.set_chess960(options.chess960)
    Book,           // call book.set_path(options.book_file)
    FutilityMargin,    // call engine.set_futility_margin_pct(options.futility_margin)
    FutilityHistory,   // call engine.set_futility_history_exempt(options.futility_history)
    QsSeePruneDepth,   // call engine.set_qs_see_prune_min_depth(options.qs_see_prune_depth)
    UnknownOption,  // unknown name — caller should emit info string
    BadValue,       // parse error   — caller should emit info string
};

struct UciOptions {
    int hash = 16;
    int threads = 1;
    int multipv = 1;
    bool ponder_option = true;
    bool analyse_mode = false;
    bool chess960 = false;
    int move_overhead = 30;
    bool own_book = true;
    std::string book_file;
    int futility_margin = 100;
    int futility_history = 2800;
    int qs_see_prune_depth = 3;

    // Emits the exact `option name …` lines expected by UCI GUIs.
    // Uses the supplied send callback so this struct stays I/O-agnostic.
    void print_options(const std::function<void(const std::string&)>& send) const;

    // Parses name/value, updates the relevant field, and returns the effect
    // that the caller (UCI) must act on. On parse failure returns BadValue;
    // for an unrecognised name returns UnknownOption.
    OptionEffect apply(const std::string& name, const std::string& value);
};
