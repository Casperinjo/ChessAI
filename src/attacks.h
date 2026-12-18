// attacks.h - which squares a piece attacks from a given square.
//
// Implemented in movegen.cpp. Handy in your evaluation too, e.g. mobility:
//     popcount(knightAttacks(sq) & ~board.pieces(us))
#pragma once

#include "bitboard.h"

// Called once at program start (main.cpp) to fill the lookup tables.
void initAttacks();

// Squares a pawn of color c on s attacks (diagonally forward; not its pushes).
Bitboard pawnAttacks(Color c, Square s);

Bitboard knightAttacks(Square s);
Bitboard kingAttacks(Square s);

// Sliding pieces: the attack stops at the first occupied square in each
// direction (that square IS included, whatever color the piece on it is).
// `occupied` = all pieces on the board, board.occupied().
Bitboard bishopAttacks(Square s, Bitboard occupied);
Bitboard rookAttacks(Square s, Bitboard occupied);
Bitboard queenAttacks(Square s, Bitboard occupied);
