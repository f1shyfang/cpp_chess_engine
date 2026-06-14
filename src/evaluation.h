#pragma once

#include "position.h"

constexpr int PAWN_VALUE = 100;
constexpr int KNIGHT_VALUE = 320;
constexpr int BISHOP_VALUE = 330;
constexpr int ROOK_VALUE = 500;
constexpr int QUEEN_VALUE = 900;
constexpr int KING_VALUE = 20000;

class Evaluation {
public:
    // White-relative static evaluation in centipawns (positive favours White).
    static int evaluate(const Position& pos);
};
