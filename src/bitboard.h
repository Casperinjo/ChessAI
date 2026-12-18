// bitboard.h - a Bitboard is a uint64_t with one bit per square.
//
// Bit i is square i (a1 = bit 0, h1 = bit 7, a8 = bit 56, h8 = bit 63), the same
// numbering as types.h. So "all white pawns" is one 64-bit number, and questions
// like "which squares does this knight attack that aren't my own pieces?" become
// a single AND:  knightAttacks(s) & ~board.pieces(WHITE)
#pragma once

#include "types.h"
#include <cstdint>
#include <string>

using Bitboard = uint64_t;

constexpr Bitboard FILE_A = 0x0101010101010101ULL;
constexpr Bitboard FILE_B = FILE_A << 1;
constexpr Bitboard FILE_G = FILE_A << 6;
constexpr Bitboard FILE_H = FILE_A << 7;
constexpr Bitboard RANK_1 = 0xFFULL;
constexpr Bitboard RANK_2 = RANK_1 << 8;
constexpr Bitboard RANK_3 = RANK_1 << 16;
constexpr Bitboard RANK_4 = RANK_1 << 24;
constexpr Bitboard RANK_5 = RANK_1 << 32;
constexpr Bitboard RANK_6 = RANK_1 << 40;
constexpr Bitboard RANK_7 = RANK_1 << 48;
constexpr Bitboard RANK_8 = RANK_1 << 56;

inline Bitboard bit(Square s) { return 1ULL << s; }               // bitboard with only square s set
inline bool testBit(Bitboard b, Square s) { return (b >> s) & 1; }
inline int popcount(Bitboard b) { return __builtin_popcountll(b); } // number of set bits
inline Square lsb(Bitboard b) { return __builtin_ctzll(b); }        // lowest set square (b must not be 0)
inline Square msb(Bitboard b) { return 63 - __builtin_clzll(b); }   // highest set square (b must not be 0)
inline Square popLsb(Bitboard& b) {                                 // return lowest square and clear it
    Square s = lsb(b);
    b &= b - 1;
    return s;
}

// Typical loop over every set square:
//     Bitboard knights = board.pieces(WHITE, KNIGHT);
//     while (knights) {
//         Square from = popLsb(knights);
//         ...
//     }

// 8x8 picture of a bitboard (rank 8 on top), for debugging:  std::cout << bitboardString(b);
inline std::string bitboardString(Bitboard b) {
    std::string out;
    for (int rank = 7; rank >= 0; rank--) {
        out += char('1' + rank);
        out += ' ';
        for (int file = 0; file < 8; file++) {
            out += testBit(b, makeSquare(file, rank)) ? 'X' : '.';
            out += ' ';
        }
        out += '\n';
    }
    out += "  a b c d e f g h\n";
    return out;
}
