// search.cpp - shared code for all AI versions: the evaluation.
//
// Your IDS + alpha-beta search now lives in versions/ids_alphabeta.cpp
// (moved there unchanged). Each version in src/versions/ can call evaluate().
//
//  Board API you'll want (board.h): sideToMove(), generateLegalMoves(list),
//  makeMove(m), undoMove(), inCheck(), isDrawByRule(), at(square), hash().

#include "search.h"
#include "attacks.h"

Algorithm parseAlgorithm(const std::string &name)
{
    if (name == "random")
        return Algorithm::Random;
    if (name == "minimax")
        return Algorithm::Minimax;
    return Algorithm::AlphaBeta;
}

const char *algorithmName(Algorithm a)
{
    switch (a)
    {
    case Algorithm::Random:
        return "random";
    case Algorithm::Minimax:
        return "minimax";
    case Algorithm::AlphaBeta:
        return "alphabeta";
    }
    return "?";
}

// ----------------------------------------------------------------------------
// Evaluation
// ----------------------------------------------------------------------------

int isolated_pawn_diff(const Board& board){

}
int blocked_pawn_diff(const Board& board){

}
int stacked_pawn_diff(const Board& board){

}

int piecediff(const Board &board, PieceType type)
{
    return popcount(board.pieces(WHITE, type)) - popcount(board.pieces(BLACK, type));
}

int matscore(const Board &board)
{
    int matsc = 0;
    matsc += 200 * piecediff(board, KING);
    matsc += 9 * piecediff(board, QUEEN);
    matsc += 5 * piecediff(board, ROOK);
    matsc += 3 * piecediff(board, BISHOP);
    matsc += 3 * piecediff(board, KNIGHT);
    int pw = 1 * piecediff(board, PAWN);


    return matsc;
}
int piecemobility(const Board &board, PieceType type, Color c)
{
    Bitboard occ = board.occupied();
    Bitboard pieces = board.pieces(board.sideToMove(), KNIGHT);
    int mobility = 0;
    while (pieces)
    {
        Square sq = popLsb(pieces);
        switch (type)
        {
        KING:
            mobility += popcount(kingAttacks(sq) & ~board.pieces(c));
            break;
        QUEEN:
            mobility += popcount(queenAttacks(sq, occ) & ~board.pieces(c));
            break;
        ROOK:
            mobility += popcount(rookAttacks(sq, occ) & ~board.pieces(c));
            break;
        BISHOP:
            mobility += popcount(bishopAttacks(sq, occ) & ~board.pieces(c));
            break;
        KNIGHT:
            mobility += popcount(knightAttacks(sq) & ~board.pieces(c));
            break;
        }
    }
    return mobility;
}
int mobscore(const Board &board)
{
    int wmob = 0;
    int bmob = 0;
    wmob += piecemobility(board, KING, WHITE);
    wmob += piecemobility(board, QUEEN, WHITE);
    wmob += piecemobility(board, ROOK, WHITE);
    wmob += piecemobility(board, BISHOP, WHITE);
    wmob += piecemobility(board, KNIGHT, WHITE);
    bmob += piecemobility(board, KING, BLACK);
    bmob += piecemobility(board, QUEEN, BLACK);
    bmob += piecemobility(board, ROOK, BLACK);
    bmob += piecemobility(board, BISHOP, BLACK);
    bmob += piecemobility(board, KNIGHT, BLACK);

    return 0.1 * (wmob - bmob);
}
// How good is this position for white (positive) or black (negative), in centipawns,
// without searching any further?
int evaluate(const Board &board)
{

    int matsc = matscore(board);
    int mobsc = mobscore(board);
    int score = matsc + mobsc;
    return board.sideToMove() == WHITE ? score : -score;
}
