// search.cpp - shared code for all AI versions: the evaluation.
//
// Your IDS + alpha-beta search now lives in versions/ids_alphabeta.cpp
// (moved there unchanged). Each version in src/versions/ can call evaluate().
//
//  Board API you'll want (board.h): sideToMove(), generateLegalMoves(list),
//  makeMove(m), undoMove(), inCheck(), isDrawByRule(), at(square), hash().

#include "search.h"
#include "attacks.h"
#include <iostream>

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

int isolated_pawns(int (&pawns_on_file)[8])
{
    int isolated_pawns = 0;
    for (size_t f = 0; f < 8; f++)
    {
        if (f == 0 && pawns_on_file[f + 1] == 0)
            isolated_pawns += pawns_on_file[f];
        else if (f == 7 && pawns_on_file[f - 1] == 0)
            isolated_pawns += pawns_on_file[f];
        else if (pawns_on_file[f - 1] == 0 && pawns_on_file[f + 1] == 0)
            isolated_pawns += pawns_on_file[f];
    }
    return isolated_pawns;
}
int blocked_pawns(const Bitboard& pawns, const Bitboard& enemy_pieces, Color c)
{
    int pawns_blocked = 0;
    if (c == WHITE)
        pawns_blocked = popcount(pawns & (enemy_pieces >> 8));
    else
        pawns_blocked = popcount(pawns & (enemy_pieces << 8));
    return pawns_blocked;
}
int stacked_pawns(int (&pawns_on_file)[8])
{
    int pawns_stacked = 0;
    for (size_t i = 0; i < 8; i++)
    {
        if (pawns_on_file[i] > 1)
            pawns_stacked += pawns_on_file[i] - 1;
    }
    return pawns_stacked;
}
void get_pawns_on_file(int (&pawns_on_file)[8], Bitboard w_pawns)
{
    for (size_t f = 0; f < 8; f++)
    {
        uint64_t file = FILE_A << f;
        pawns_on_file[f] = popcount(w_pawns & file);
    }
}

int piecediff(const Board &board, PieceType type)
{
    return popcount(board.pieces(WHITE, type)) - popcount(board.pieces(BLACK, type));
}

int pawn_diff(const Board &board)
{
    auto w_pawns = board.pieces(WHITE, PAWN);
    auto w_pieces = board.pieces(WHITE);
    auto b_pieces = board.pieces(BLACK);
    auto b_pawns = board.pieces(BLACK, PAWN);
    uint64_t FILE_A = 0x0101010101010101ULL;
    int pw = 1 * piecediff(board, PAWN);
    int w_pawns_on_file[8];
    int b_pawns_on_file[8];
    get_pawns_on_file(w_pawns_on_file, w_pawns);
    get_pawns_on_file(b_pawns_on_file, b_pawns);
    int isol_diff = isolated_pawns(w_pawns_on_file) - isolated_pawns(b_pawns_on_file);
    int stack_diff = stacked_pawns(w_pawns_on_file) - stacked_pawns(b_pawns_on_file);
    int block_diff = blocked_pawns(w_pawns, b_pieces, WHITE) - blocked_pawns(b_pawns, w_pieces, BLACK);

    return pw - 0.5 * (isol_diff + stack_diff + block_diff);
}

int matscore(const Board &board)
{
    int matsc = 0;
    matsc += 200 * piecediff(board, KING);
    matsc += 9 * piecediff(board, QUEEN);
    matsc += 5 * piecediff(board, ROOK);
    matsc += 3 * piecediff(board, BISHOP);
    matsc += 3 * piecediff(board, KNIGHT);
    matsc += pawn_diff(board);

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
