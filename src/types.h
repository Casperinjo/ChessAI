// types.h - basic chess types shared by the whole engine.
//
// Board layout: squares are numbered 0..63 with a1 = 0, b1 = 1, ..., h1 = 7,
// a2 = 8, ..., h8 = 63. So square = rank * 8 + file, and moving "up" one rank
// (towards black) is +8.
#pragma once

#include <cstdint>
#include <string>

enum Color : int { WHITE = 0, BLACK = 1 };
inline Color operator~(Color c) { return Color(c ^ 1); }

enum PieceType : int { NO_PIECE_TYPE = 0, PAWN, KNIGHT, BISHOP, ROOK, QUEEN, KING };

// A Piece packs its color and type: piece = color * 8 + type (0 = empty square).
enum Piece : int {
    EMPTY = 0,
    W_PAWN = 1, W_KNIGHT, W_BISHOP, W_ROOK, W_QUEEN, W_KING,
    B_PAWN = 9, B_KNIGHT, B_BISHOP, B_ROOK, B_QUEEN, B_KING
};

inline PieceType typeOf(Piece p) { return PieceType(p & 7); }
inline Color colorOf(Piece p) { return Color(p >> 3); }   // only meaningful if p != EMPTY
inline Piece makePiece(Color c, PieceType t) { return Piece(c * 8 + t); }

using Square = int;
constexpr Square NO_SQUARE = -1;

inline int fileOf(Square s) { return s & 7; }   // 0 = file a
inline int rankOf(Square s) { return s >> 3; }  // 0 = rank 1
inline Square makeSquare(int file, int rank) { return rank * 8 + file; }
inline bool onBoard(int file, int rank) { return file >= 0 && file < 8 && rank >= 0 && rank < 8; }

std::string squareName(Square s);             // 12 -> "e2"
Square parseSquare(const std::string& name);  // "e2" -> 12, NO_SQUARE if invalid

// Castling rights bitmask
enum CastlingRight : int { WHITE_OO = 1, WHITE_OOO = 2, BLACK_OO = 4, BLACK_OOO = 8 };

// Move flags (bit set)
enum MoveFlag : uint8_t {
    FLAG_QUIET      = 0,
    FLAG_CAPTURE    = 1,
    FLAG_DOUBLE     = 2,   // pawn moved two squares
    FLAG_EN_PASSANT = 4,   // also has FLAG_CAPTURE
    FLAG_CASTLE     = 8,   // king move; rook is moved by makeMove()
};

struct Move {
    uint8_t from = 0;
    uint8_t to = 0;
    uint8_t promotion = NO_PIECE_TYPE;  // KNIGHT/BISHOP/ROOK/QUEEN when promoting
    uint8_t flags = FLAG_QUIET;

    bool isCapture() const { return flags & FLAG_CAPTURE; }
    bool isPromotion() const { return promotion != NO_PIECE_TYPE; }
    bool isCastle() const { return flags & FLAG_CASTLE; }
    bool isEnPassant() const { return flags & FLAG_EN_PASSANT; }
    bool operator==(const Move& o) const {
        return from == o.from && to == o.to && promotion == o.promotion;
    }
    bool operator!=(const Move& o) const { return !(*this == o); }
};

// Fixed-size move list: no heap allocation, which matters inside a search
// that generates moves millions of times. 256 > max legal moves in any position (218).
struct MoveList {
    Move moves[256];
    int count = 0;

    void push(const Move& m) { moves[count++] = m; }
    int size() const { return count; }
    bool empty() const { return count == 0; }
    Move& operator[](int i) { return moves[i]; }
    const Move& operator[](int i) const { return moves[i]; }
    Move* begin() { return moves; }
    Move* end() { return moves + count; }
    const Move* begin() const { return moves; }
    const Move* end() const { return moves + count; }
};
