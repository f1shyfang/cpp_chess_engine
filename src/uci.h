#pragma once

#include "book.h"
#include "position.h"
#include "search.h"
#include "time_manager.h"
#include "uci_options.h"
#include <atomic>
#include <string>
#include <thread>

class UCI {
public:
    void run();

private:
    Position pos;
    Search engine;
    OpeningBook book;
    bool debug_mode = false;
    UciOptions options;

    std::atomic<bool> stop_requested{false};
    std::atomic<bool> ponder_hit_requested{false};
    std::thread worker;

    void join_worker_if_needed();
    void send_line(const std::string& line);
    void send_info_string(const std::string& msg);

    void handle_uci();
    void handle_isready();
    void handle_debug(const std::string& line);
    void handle_setoption(const std::string& line);
    void handle_ucinewgame();
    void handle_position(const std::string& line);
    void handle_go(const std::string& line);
    void handle_stop();
    void handle_ponderhit();
    void handle_register(const std::string& line);
    void handle_print_board();

    void run_search_worker(Position start_pos, UciGoParams params);
};
