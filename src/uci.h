#pragma once

#include "book.h"
#include "position.h"
#include "search.h"
#include <atomic>
#include <cstdint>
#include <string>
#include <thread>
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

class UCI {
public:
    void run();

private:
    Position pos;
    Search engine;
    OpeningBook book;
    bool debug_mode = false;
    bool analyse_mode = false;
    bool ponder_option = true;
    bool own_book = true;
    bool chess960 = false;
    int multipv = 1;
    int move_overhead = 30;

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
