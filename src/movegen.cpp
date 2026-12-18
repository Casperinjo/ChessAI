// movegen.cpp - attack bitboards and legal move generation (bitboards).
//
// Finished and verified with `make test` (perft), so you can trust the moves
// your search gets from board.generateLegalMoves().
//
// How it works:
//   - Knights, kings and pawns: their attacks from each square are precomputed
//     once in initAttacks() and looked up in a table.
//   - Bishops, rooks, queens ("sliders"): for each square and each of the 8
//     directions we precompute the full ray to the board edge. At run time we
//     find the first blocker on the ray and cut the ray off behind it
//     (the "classical approach"; magic bitboards are the faster upgrade).
//   - Legal moves = pseudo-legal moves that don't leave the own king attacked,
//     checked by making each move and undoing it.

#include "attacks.h"
#include "board.h"

// ---------------------------------------------------------------------------
// Attack tables
// ---------------------------------------------------------------------------

namespace {

// Directions: the first four step to HIGHER square numbers, the last four to lower.
enum Direction { NORTH, NORTH_EAST, EAST, NORTH_WEST, SOUTH, SOUTH_WEST, WEST, SOUTH_EAST };
const int DIR_DELTA[8][2] = {  // (file delta, rank delta)
    {0, 1}, {1, 1}, {1, 0}, {-1, 1}, {0, -1}, {-1, -1}, {-1, 0}, {1, -1}};

Bitboard PAWN_ATTACKS[2][64];
Bitboard KNIGHT_ATTACKS[64];
Bitboard KING_ATTACKS[64];
Bitboard RAYS[8][64];   // RAYS[dir][sq]: all squares from sq to the edge in dir (sq excluded)

Bitboard stepAttacks(Square s, const int (*deltas)[2], int n) {
    Bitboard b = 0;
    for (int i = 0; i < n; i++) {
        int f = fileOf(s) + deltas[i][0], r = rankOf(s) + deltas[i][1];
        if (onBoard(f, r)) b |= bit(makeSquare(f, r));
    }
    return b;
}

// Attacks along one direction, stopped by the first piece in `occupied` (included).
inline Bitboard rayAttacks(Direction d, Square s, Bitboard occupied) {
    Bitboard ray = RAYS[d][s];
    Bitboard blockers = ray & occupied;
    if (blockers) {
        Square first = d < SOUTH ? lsb(blockers) : msb(blockers);  // nearest blocker
        ray ^= RAYS[d][first];                                      // remove everything behind it
    }
    return ray;
}

}  // namespace

void initAttacks() {
    static const int KNIGHT[8][2] = {{1, 2}, {2, 1}, {2, -1}, {1, -2}, {-1, -2}, {-2, -1}, {-2, 1}, {-1, 2}};
    static const int KING[8][2] = {{1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1}};
    static const int WHITE_PAWN[2][2] = {{-1, 1}, {1, 1}};
    static const int BLACK_PAWN[2][2] = {{-1, -1}, {1, -1}};

    for (Square s = 0; s < 64; s++) {
        KNIGHT_ATTACKS[s] = stepAttacks(s, KNIGHT, 8);
        KING_ATTACKS[s] = stepAttacks(s, KING, 8);
        PAWN_ATTACKS[WHITE][s] = stepAttacks(s, WHITE_PAWN, 2);
        PAWN_ATTACKS[BLACK][s] = stepAttacks(s, BLACK_PAWN, 2);
        for (int d = 0; d < 8; d++) {
            Bitboard ray = 0;
            int f = fileOf(s) + DIR_DELTA[d][0], r = rankOf(s) + DIR_DELTA[d][1];
            for (; onBoard(f, r); f += DIR_DELTA[d][0], r += DIR_DELTA[d][1]) ray |= bit(makeSquare(f, r));
            RAYS[d][s] = ray;
        }
    }
}

Bitboard pawnAttacks(Color c, Square s) { return PAWN_ATTACKS[c][s]; }
Bitboard knightAttacks(Square s) { return KNIGHT_ATTACKS[s]; }
Bitboard kingAttacks(Square s) { return KING_ATTACKS[s]; }

Bitboard bishopAttacks(Square s, Bitboard occupied) {
    return rayAttacks(NORTH_EAST, s, occupied) | rayAttacks(NORTH_WEST, s, occupied) |
           rayAttacks(SOUTH_EAST, s, occupied) | rayAttacks(SOUTH_WEST, s, occupied);
}

Bitboard rookAttacks(Square s, Bitboard occupied) {
    return rayAttacks(NORTH, s, occupied) | rayAttacks(SOUTH, s, occupied) |
           rayAttacks(EAST, s, occupied) | rayAttacks(WEST, s, occupied);
}

Bitboard queenAttacks(Square s, Bitboard occupied) {
    return bishopAttacks(s, occupied) | rookAttacks(s, occupied);
}

// ---------------------------------------------------------------------------
// Attack detection
// ---------------------------------------------------------------------------

// Look outwards from s with each piece's attack pattern: if it hits an enemy
// piece of that kind, that piece attacks s. (Attacks are symmetric, except
// pawns, which is why we use the pawn attacks of the OTHER color.)
bool Board::isSquareAttacked(Square s, Color by) const {
    const Bitboard occ = occupied();
    if (pawnAttacks(~by, s) & pieces(by, PAWN)) return true;
    if (knightAttacks(s) & pieces(by, KNIGHT)) return true;
    if (kingAttacks(s) & pieces(by, KING)) return true;
    if (bishopAttacks(s, occ) & (pieces(by, BISHOP) | pieces(by, QUEEN))) return true;
    if (rookAttacks(s, occ) & (pieces(by, ROOK) | pieces(by, QUEEN))) return true;
    return false;
}

// ---------------------------------------------------------------------------
// Move generation
// ---------------------------------------------------------------------------

void Board::generatePseudoLegalMoves(MoveList& list) const {
    list.count = 0;
    genPawnMoves(list);
    genKnightMoves(list);
    genBishopMoves(list);
    genRookMoves(list);
    genQueenMoves(list);
    genKingMoves(list);
    genCastlingMoves(list);
}

void Board::generateLegalMoves(MoveList& list) {
    MoveList pseudo;
    generatePseudoLegalMoves(pseudo);
    list.count = 0;
    const Color us = side_;
    for (const Move& m : pseudo) {
        makeMove(m);
        if (!isSquareAttacked(kingSq_[us], ~us)) list.push(m);
        undoMove();
    }
}

namespace {

// One move per target square; captures where the target holds an enemy piece.
inline void addMoves(Square from, Bitboard targets, Bitboard enemies, MoveList& list) {
    while (targets) {
        Square to = popLsb(targets);
        uint8_t flags = (enemies & bit(to)) ? FLAG_CAPTURE : FLAG_QUIET;
        list.push(Move{uint8_t(from), uint8_t(to), NO_PIECE_TYPE, flags});
    }
}

// A pawn reaching the last rank becomes one of four moves, one per promotion piece.
inline void addPawnMove(Square from, Square to, uint8_t flags, MoveList& list) {
    if (rankOf(to) == 0 || rankOf(to) == 7) {
        for (PieceType p : {QUEEN, ROOK, BISHOP, KNIGHT})
            list.push(Move{uint8_t(from), uint8_t(to), uint8_t(p), flags});
    } else {
        list.push(Move{uint8_t(from), uint8_t(to), NO_PIECE_TYPE, flags});
    }
}

}  // namespace

void Board::genPawnMoves(MoveList& list) const {
    const Color us = side_;
    const int up = us == WHITE ? 8 : -8;
    const int startRank = us == WHITE ? 1 : 6;
    const Bitboard occ = occupied();
    const Bitboard enemies = pieces(~us);

    Bitboard pawns = pieces(us, PAWN);
    while (pawns) {
        Square from = popLsb(pawns);

        // Pushes (a pawn is never on the last rank, so from + up is on the board)
        Square one = from + up;
        if (!(occ & bit(one))) {
            addPawnMove(from, one, FLAG_QUIET, list);
            Square two = one + up;
            if (rankOf(from) == startRank && !(occ & bit(two)))
                list.push(Move{uint8_t(from), uint8_t(two), NO_PIECE_TYPE, FLAG_DOUBLE});
        }

        // Captures
        Bitboard captures = pawnAttacks(us, from) & enemies;
        while (captures) addPawnMove(from, popLsb(captures), FLAG_CAPTURE, list);

        // En passant
        if (ep_ != NO_SQUARE && (pawnAttacks(us, from) & bit(ep_)))
            list.push(Move{uint8_t(from), uint8_t(ep_), NO_PIECE_TYPE, uint8_t(FLAG_CAPTURE | FLAG_EN_PASSANT)});
    }
}

void Board::genKnightMoves(MoveList& list) const {
    const Bitboard own = pieces(side_), enemies = pieces(~side_);
    Bitboard knights = pieces(side_, KNIGHT);
    while (knights) {
        Square from = popLsb(knights);
        addMoves(from, knightAttacks(from) & ~own, enemies, list);
    }
}

void Board::genBishopMoves(MoveList& list) const {
    const Bitboard own = pieces(side_), enemies = pieces(~side_), occ = occupied();
    Bitboard bishops = pieces(side_, BISHOP);
    while (bishops) {
        Square from = popLsb(bishops);
        addMoves(from, bishopAttacks(from, occ) & ~own, enemies, list);
    }
}

void Board::genRookMoves(MoveList& list) const {
    const Bitboard own = pieces(side_), enemies = pieces(~side_), occ = occupied();
    Bitboard rooks = pieces(side_, ROOK);
    while (rooks) {
        Square from = popLsb(rooks);
        addMoves(from, rookAttacks(from, occ) & ~own, enemies, list);
    }
}

void Board::genQueenMoves(MoveList& list) const {
    const Bitboard own = pieces(side_), enemies = pieces(~side_), occ = occupied();
    Bitboard queens = pieces(side_, QUEEN);
    while (queens) {
        Square from = popLsb(queens);
        addMoves(from, queenAttacks(from, occ) & ~own, enemies, list);
    }
}

void Board::genKingMoves(MoveList& list) const {
    const Square from = kingSq_[side_];
    addMoves(from, kingAttacks(from) & ~pieces(side_), pieces(~side_), list);
}

void Board::genCastlingMoves(MoveList& list) const {
    const Color us = side_, them = ~side_;
    const Square e = us == WHITE ? makeSquare(4, 0) : makeSquare(4, 7);
    const int kingSide = us == WHITE ? WHITE_OO : BLACK_OO;
    const int queenSide = us == WHITE ? WHITE_OOO : BLACK_OOO;
    const Piece rook = makePiece(us, ROOK);
    const Bitboard occ = occupied();

    if (kingSq_[us] != e || !(castling_ & (kingSide | queenSide))) return;
    if (isSquareAttacked(e, them)) return;  // can't castle out of check

    // King side: f and g empty; the king may not pass through or land on an attacked square.
    if ((castling_ & kingSide) && !(occ & (bit(e + 1) | bit(e + 2))) && squares_[e + 3] == rook &&
        !isSquareAttacked(e + 1, them) && !isSquareAttacked(e + 2, them))
        list.push(Move{uint8_t(e), uint8_t(e + 2), NO_PIECE_TYPE, FLAG_CASTLE});

    // Queen side: d, c and b empty (b may be attacked: only the king's path matters).
    if ((castling_ & queenSide) && !(occ & (bit(e - 1) | bit(e - 2) | bit(e - 3))) && squares_[e - 4] == rook &&
        !isSquareAttacked(e - 1, them) && !isSquareAttacked(e - 2, them))
        list.push(Move{uint8_t(e), uint8_t(e - 2), NO_PIECE_TYPE, FLAG_CASTLE});
}
