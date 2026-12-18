// search.h - the AI interface. The implementation (search.cpp) is YOUR part.
#pragma once

#include "board.h"
#include <cstdint>
#include <string>

// Scores are in centipawns (100 = one pawn), from WHITE's point of view:
// positive = good for white, negative = good for black.
constexpr int MATE_SCORE = 100000;        // score of "white has mated black"
constexpr int INF = 1000000;

// (The board no longer uses Algorithm: it picks AI versions from engines.h.
//  Kept because search.cpp may still refer to it.)
enum class Algorithm { Random, Minimax, AlphaBeta };

Algorithm parseAlgorithm(const std::string& name);   // "random" | "minimax" | "alphabeta"
const char* algorithmName(Algorithm a);

struct SearchOptions {
    Algorithm algorithm = Algorithm::AlphaBeta;
    int depth = 4;            // plies (half-moves) to look ahead
};

struct SearchResult {
    Move bestMove;
    bool hasMove = false;     // false if there are no legal moves
    int score = 0;            // from white's point of view
    int depthReached = 0;     // deepest fully searched depth (set this with iterative deepening;
                              // 0 = not set, then options.depth is shown)
    uint64_t nodes = 0;       // positions visited - compare minimax vs alpha-beta!
    double timeMs = 0;
    std::string note;         // anything you want shown in the UI
};

// Static evaluation of a position, from white's point of view.
int evaluate(const Board& board);

// Pick a move for the side to move. Never changes `board` (it undoes everything it tries).
SearchResult findBestMove(Board& board, const SearchOptions& options);
