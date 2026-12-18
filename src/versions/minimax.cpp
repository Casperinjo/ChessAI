// minimax.cpp - plain fixed-depth minimax (no pruning), as a baseline to compare
// your IDS + alpha-beta against. Searches exactly options.depth plies.
//
// White is the maximizing player and black the minimizing player, so all scores
// here are from WHITE's point of view (as SearchResult::score expects).
// It uses your shared evaluate(), which scores from the side to move's point of
// view, so whiteScore() converts that.
//
// Expect it to reach the same best score as alpha-beta at the same depth, while
// visiting many more nodes: that's what pruning saves.

#include "../search.h"

#include <algorithm>
#include <chrono>
#include <random>

namespace {

uint64_t nodes = 0;

int whiteScore(const Board& board) {
    int score = evaluate(board);
    return board.sideToMove() == WHITE ? score : -score;
}

int minimax(Board& board, int depth, int ply) {
    nodes++;

    MoveList moves;
    board.generateLegalMoves(moves);
    if (moves.empty()) {
        if (!board.inCheck()) return 0;                         // stalemate
        // Checkmate: the side to move lost. Prefer faster mates (smaller ply).
        return board.sideToMove() == WHITE ? -MATE_SCORE + ply : MATE_SCORE - ply;
    }
    if (board.isDrawByRule()) return 0;
    if (depth == 0) return whiteScore(board);

    const bool maximizing = board.sideToMove() == WHITE;
    int best = maximizing ? -INF : INF;
    for (const Move& m : moves) {
        board.makeMove(m);
        int score = minimax(board, depth - 1, ply + 1);
        board.undoMove();
        best = maximizing ? std::max(best, score) : std::min(best, score);
    }
    return best;
}

}  // namespace

SearchResult minimaxVersion(Board& board, const SearchOptions& options) {
    SearchResult result;
    auto start = std::chrono::steady_clock::now();
    nodes = 0;

    MoveList moves;
    board.generateLegalMoves(moves);
    if (moves.empty()) return result;

    // Shuffle so that among equally good moves a random one is picked
    // (otherwise it would always play the first, e.g. a3 in the opening).
    static std::mt19937 rng{std::random_device{}()};
    std::shuffle(moves.begin(), moves.end(), rng);

    const int depth = std::max(1, options.depth);
    const bool maximizing = board.sideToMove() == WHITE;
    int best = maximizing ? -INF : INF;

    for (const Move& m : moves) {
        board.makeMove(m);
        int score = minimax(board, depth - 1, 1);
        board.undoMove();
        if (maximizing ? score > best : score < best) {
            best = score;
            result.bestMove = m;
            result.hasMove = true;
        }
    }

    result.score = best;
    result.depthReached = depth;
    result.nodes = nodes;
    result.timeMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    return result;
}
