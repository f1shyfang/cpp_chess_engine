#include "uci.h"
#include <iostream>
#include <sstream>

void UCI::run() {
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream ss(line);
        std::string cmd;
        ss >> cmd;
        
        if (cmd == "uci") {
            handle_uci();
        } else if (cmd == "isready") {
            handle_isready();
        } else if (cmd == "position") {
            handle_position(line);
        } else if (cmd == "go") {
            handle_go(line);
        } else if (cmd == "quit") {
            break;
        }
    }
}

void UCI::handle_uci() {
    std::cout << "id name Chess Engine v1.0\n";
    std::cout << "id author Copilot\n";
    std::cout << "uciok\n";
}

void UCI::handle_isready() {
    std::cout << "readyok\n";
}

void UCI::handle_position(const std::string& command) {
    std::istringstream ss(command);
    std::string cmd, position_type;
    ss >> cmd >> position_type;
    
    if (position_type == "startpos") {
        pos.set_fen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
        
        std::string moves_cmd;
        if (ss >> moves_cmd && moves_cmd == "moves") {
            std::string move_str;
            while (ss >> move_str) {
                std::vector<Move> legal_moves;
                pos.generate_legal_moves(legal_moves);
                // Parse and make move (simplified)
            }
        }
    } else if (position_type == "fen") {
        std::string fen;
        for (int i = 0; i < 6; i++) {
            std::string part;
            if (ss >> part) {
                fen += part + " ";
            }
        }
        pos.set_fen(fen);
    }
}

void UCI::handle_go(const std::string& command) {
    std::istringstream ss(command);
    std::string cmd, token;
    int depth = 6;
    
    while (ss >> token) {
        if (token == "depth" && ss >> depth) {
            break;
        }
    }
    
    Move best_move = engine.search_best_move(pos, depth);
    
    std::cout << "bestmove ";
    std::cout << static_cast<char>('a' + Bitboards::file(best_move.from()));
    std::cout << static_cast<char>('1' + Bitboards::rank(best_move.from()));
    std::cout << static_cast<char>('a' + Bitboards::file(best_move.to()));
    std::cout << static_cast<char>('1' + Bitboards::rank(best_move.to()));
    std::cout << "\n";
}
