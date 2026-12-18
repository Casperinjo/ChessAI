// ids_alphabeta.cpp - IDS + alpha-beta: iterative deepening with alpha-beta,
// on a time budget. Moved here unchanged from search.cpp.
// evaluate() is shared and stays in search.cpp.

#include "../search.h"
#include <algorithm>
#include <chrono>
#include <iostream>

class SearchTimer
{
    std::chrono::steady_clock::time_point deadline_;
    int counter_ = 0;
    bool expired_ = false;

public:
    explicit SearchTimer(std::chrono::milliseconds budget) : deadline_(std::chrono::steady_clock::now() + budget) {}

    bool expired()
    {
        if (expired_)
            return true;
        if ((++counter_ & 0xFFF) == 0)
        {
            expired_ = std::chrono::steady_clock::now() >= deadline_;
        }
        return expired_;
    }
    std::chrono::milliseconds remaining() const
    {
        return std::chrono::duration_cast<std::chrono::milliseconds>(
            deadline_ - std::chrono::steady_clock::now());
    }
};

// Count the positions your search visits and report it in SearchResult::nodes.
static uint64_t g_nodes = 0;
static auto timebudget_ = std::chrono::milliseconds(500);

// ----------------------------------------------------------------------------
// Search
// ----------------------------------------------------------------------------

// Plain minimax: the value of the position, searching `depth` more plies.
// `ply` = distance from the root, if you want it (e.g. for scoring faster mates).
[[maybe_unused]] static int minimax(Board &board, int depth, int ply)
{
    // TODO
    return 0;
}

// Minimax with alpha-beta pruning.
[[maybe_unused]] static int alphaBeta(Board &board, int depth, int alpha, int beta, int ply, SearchTimer &timer)
{
    // 1. Draw by rule (50-move, repetition, insufficient material)
    if (ply > 0 && board.isDrawByRule())
        return 0;
    if (depth == 0)
        return evaluate(board);

    // 3. No legal moves = checkmate or stalemate
    MoveList moves;
    board.generateLegalMoves(moves);
    if (moves.empty())
        return board.inCheck() ? -MATE_SCORE + ply : 0;
    
    int eval = -INF;
    for (size_t i = 0; i < moves.count; i++)
    {
        for (size_t j = i; j < moves.count; j++)
        {
            if(moves[j].flags == FLAG_CAPTURE){
                auto tmp = moves[i];
                moves[i] = moves[j];
                moves[j] = tmp;
            }
        }

        board.makeMove(moves[i]);
        eval = std::max(eval, -alphaBeta(board, depth - 1, -beta, -alpha, ++ply, timer));
        board.undoMove();
        if (alpha >= beta)
            break;
        alpha = std::max(eval, alpha);
        g_nodes++;

        if (timer.expired())
        {
            break;
        }
    }

    return eval;
}

static SearchResult searchRoot(Board &board, int depth, SearchTimer &timer)
{
    MoveList moves;
    board.generateLegalMoves(moves);
    int best_eval = -INF;
    Move best;
    for (auto &&move : moves)
    {
        board.makeMove(move);
        int eval = -alphaBeta(board, depth, -INF, INF, 0, timer);
        board.undoMove();
        if (timer.expired())
            break;
        if (eval >= best_eval)
        {
            best_eval = eval;
            best = move;
        }
    }
    SearchResult result = {
        best,
        best.from != best.to,
        best_eval,
        depth,
        g_nodes,
        (double)(timebudget_.count() - timer.remaining().count()),
    };
    return result;
}

// Optional: put the most promising moves first so alpha-beta prunes more.
[[maybe_unused]] static void orderMoves(const Board &board, MoveList &moves)
{
    // TODO
}

// ----------------------------------------------------------------------------
// Entry point, called by the server and by `./chess bench`
// ----------------------------------------------------------------------------

// Choose a move for the side to move, using options.algorithm and options.depth.
// Leave the board as you found it. Fill in the result: bestMove, hasMove = true,
// score, nodes, timeMs (and a note if you like).
//
// While this returns hasMove = false, the server falls back to a random move.
SearchResult move_ordering_tt_version(Board &board, const SearchOptions &options)
{
    SearchTimer timer(timebudget_);
    SearchResult result;
    size_t MAX_DETPH = 60;

    for (size_t depth = 1; depth < MAX_DETPH; depth++)
    {
        SearchResult new_result = searchRoot(board, depth, timer);
        if (timer.expired())
        {
            break;
        }
        result = new_result;
    }
    if (!result.hasMove)
    {
        std::cout << "DIDNT RETURN MOVE" << std::endl;
    }
    
    return result;
}
