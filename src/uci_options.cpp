#include "uci_options.h"

void UciOptions::print_options(const std::function<void(const std::string&)>& send) const {
    send("option name Hash type spin default 16 min 1 max 33554432");
    send("option name Threads type spin default 1 min 1 max 512");
    send("option name MultiPV type spin default 1 min 1 max 500");
    send("option name Ponder type check default true");
    send("option name UCI_AnalyseMode type check default false");
    send("option name UCI_Chess960 type check default false");
    send("option name Move Overhead type spin default 30 min 0 max 5000");
    send("option name Clear Hash type button");
    send("option name OwnBook type check default true");
    send("option name Book File type string default");
    send("option name FutilityMargin type spin default 100 min 50 max 200");
    send("option name FutilityHistory type spin default 2800 min 0 max 20000");
    send("option name QSSeePruneDepth type spin default 3 min 2 max 6");
}

OptionEffect UciOptions::apply(const std::string& name, const std::string& value) {
    try {
        if (name == "Hash") {
            hash = std::stoi(value);
            return OptionEffect::Hash;
        }
        if (name == "Threads") {
            threads = std::stoi(value);
            return OptionEffect::Threads;
        }
        if (name == "MultiPV") {
            int m = std::stoi(value);
            if (m < 1) m = 1;
            if (m > 500) m = 500;
            multipv = m;
            return OptionEffect::None;
        }
        if (name == "Ponder") {
            ponder_option = (value == "true");
            return OptionEffect::None;
        }
        if (name == "UCI_AnalyseMode") {
            analyse_mode = (value == "true");
            return OptionEffect::None;
        }
        if (name == "UCI_Chess960") {
            chess960 = (value == "true");
            return OptionEffect::Chess960;
        }
        if (name == "Move Overhead") {
            int mo = std::stoi(value);
            if (mo < 0) mo = 0;
            if (mo > 5000) mo = 5000;
            move_overhead = mo;
            return OptionEffect::None;
        }
        if (name == "Clear Hash") {
            return OptionEffect::ClearHash;
        }
        if (name == "OwnBook") {
            own_book = (value == "true");
            return OptionEffect::None;
        }
        if (name == "Book File") {
            book_file = value;
            return OptionEffect::Book;
        }
        if (name == "FutilityMargin") {
            futility_margin = std::stoi(value);
            return OptionEffect::FutilityMargin;
        }
        if (name == "FutilityHistory") {
            futility_history = std::stoi(value);
            return OptionEffect::FutilityHistory;
        }
        if (name == "QSSeePruneDepth") {
            qs_see_prune_depth = std::stoi(value);
            return OptionEffect::QsSeePruneDepth;
        }
        return OptionEffect::UnknownOption;
    } catch (...) {
        return OptionEffect::BadValue;
    }
}
