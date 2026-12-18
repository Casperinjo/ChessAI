// board.h - the rules of chess: position, legal move generation, make/undo.
//
// Split in two files:
//   board.cpp    position bookkeeping: FEN, make/undo, hashing, game end, notation (done)
//   movegen.cpp  attack bitboards, move generation and attack detection
//
// All of it is finished and tested with perft (`make test`), so your search
// (search.cpp) can trust that generateLegalMoves() returns exactly the legal moves.
//
// The position is stored twice, kept in sync by board.cpp:
//   - bitboards: one per (color, piece type), plus one per color  -> fast set operations
//   - a 64-square array: which piece is on a square                -> fast lookup
#pragma once

#include "bitboard.h"
#include "types.h"
#include <string>
#include <vector>

enum class GameStatus {
    Ongoing,
    Checkmate,           // side to move is mated
    Stalemate,
    DrawFiftyMove,
    DrawRepetition,      // threefold repetition
    DrawInsufficient,    // e.g. king vs king, king+knight vs king
};

const char* statusName(GameStatus s);

class Board {
public:
    static const char* START_FEN;

    Board();                                   // starting position
    bool setFen(const std::string& fen);       // returns false on malformed FEN
    std::string fen() const;

    // --- Querying the position ---------------------------------------------
    Piece at(Square s) const { return squares_[s]; }
    Bitboard pieces(Color c, PieceType t) const { return byPiece_[makePiece(c, t)]; }
    Bitboard pieces(Color c) const { return byColor_[c]; }          // all pieces of one color
    Bitboard occupied() const { return byColor_[WHITE] | byColor_[BLACK]; }
    Color sideToMove() const { return side_; }
    Square kingSquare(Color c) const { return kingSq_[c]; }
    Square enPassantSquare() const { return ep_; }
    int castlingRights() const { return castling_; }
    int halfmoveClock() const { return halfmove_; }
    int fullmoveNumber() const { return fullmove_; }
    uint64_t hash() const { return hash_; }    // Zobrist key: handy for a transposition table
    int plyCount() const { return (int)history_.size(); }

    // --- Moves --------------------------------------------------------------
    // All legal moves for the side to move. (Non-const: it tries each move.)
    void generateLegalMoves(MoveList& list);
    // Moves that obey piece movement but may leave the own king in check.
    void generatePseudoLegalMoves(MoveList& list) const;

    void makeMove(const Move& m);   // must be a legal move (from generateLegalMoves)
    void undoMove();                // undoes the last makeMove

    // --- Attacks / check ----------------------------------------------------
    bool isSquareAttacked(Square s, Color byColor) const;
    bool inCheck() const { return isSquareAttacked(kingSq_[side_], ~side_); }

    // --- Game end -----------------------------------------------------------
    GameStatus status();                 // full check incl. mate/stalemate (generates moves)
    bool isDrawByRule() const;           // fifty-move, repetition, insufficient material
    bool isRepetition(int times = 2) const;  // has the current position occurred `times` times before?
    bool insufficientMaterial() const;

    // --- Notation -----------------------------------------------------------
    static std::string toUci(const Move& m);            // "e2e4", "e7e8q"
    bool parseUci(const std::string& uci, Move& out);   // finds the matching legal move
    std::string toSan(const Move& m);                   // "Nf3", "exd5", "O-O", "e8=Q+"

    // Counts leaf nodes of the legal move tree: the standard move-generator test.
    uint64_t perft(int depth);

    std::string pretty() const;   // ASCII board for debugging

private:
    struct StateInfo {     // what undoMove() needs to restore
        Move move;
        Piece captured;
        int castling;
        Square ep;
        int halfmove;
        uint64_t hash;
    };

    void clear();
    void putPiece(Square s, Piece p);
    void removePiece(Square s);
    void movePiece(Square from, Square to);
    uint64_t computeHash() const;

    // Move generators per piece type, called by generatePseudoLegalMoves (movegen.cpp).
    // Each one appends the moves of ALL of side_'s pieces of that type to `list`.
    void genPawnMoves(MoveList& list) const;
    void genKnightMoves(MoveList& list) const;
    void genBishopMoves(MoveList& list) const;
    void genRookMoves(MoveList& list) const;
    void genQueenMoves(MoveList& list) const;
    void genKingMoves(MoveList& list) const;
    void genCastlingMoves(MoveList& list) const;

    Bitboard byPiece_[16] = {};   // indexed by Piece, e.g. byPiece_[W_KNIGHT]
    Bitboard byColor_[2] = {};
    Piece squares_[64];
    Color side_ = WHITE;
    int castling_ = 0;
    Square ep_ = NO_SQUARE;       // square a pawn can capture onto en passant
    int halfmove_ = 0;
    int fullmove_ = 1;
    Square kingSq_[2] = {NO_SQUARE, NO_SQUARE};
    uint64_t hash_ = 0;
    std::vector<StateInfo> history_;
};
