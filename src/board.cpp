// board.cpp - position bookkeeping: FEN, make/undo, hashing, game end, notation.
// Move generation lives in movegen.cpp.
#include "board.h"

#include <cstdlib>
#include <sstream>

// ---------------------------------------------------------------------------
// Small helpers
// ---------------------------------------------------------------------------

std::string squareName(Square s) {
    std::string n;
    n += char('a' + fileOf(s));
    n += char('1' + rankOf(s));
    return n;
}

Square parseSquare(const std::string& name) {
    if (name.size() != 2) return NO_SQUARE;
    int f = name[0] - 'a', r = name[1] - '1';
    return onBoard(f, r) ? makeSquare(f, r) : NO_SQUARE;
}

const char* statusName(GameStatus s) {
    switch (s) {
        case GameStatus::Ongoing: return "ongoing";
        case GameStatus::Checkmate: return "checkmate";
        case GameStatus::Stalemate: return "stalemate";
        case GameStatus::DrawFiftyMove: return "draw_fifty_move";
        case GameStatus::DrawRepetition: return "draw_repetition";
        case GameStatus::DrawInsufficient: return "draw_insufficient_material";
    }
    return "?";
}

static const char PIECE_CHARS[] = " PNBRQK  pnbrqk";

static Piece pieceFromChar(char c) {
    for (int i = 1; i < 16; i++)
        if (PIECE_CHARS[i] == c && c != ' ') return Piece(i);
    return EMPTY;
}

// castling_ &= CASTLE_MASK[from] & CASTLE_MASK[to] removes rights when a king or
// rook moves away, or a rook is captured on its home square.
static int CASTLE_MASK[64];

// Zobrist keys: one random 64-bit number per (piece, square), castling state,
// en-passant file and side to move. XOR them together to hash a position.
struct Zobrist {
    uint64_t piece[16][64];
    uint64_t castling[16];
    uint64_t epFile[8];
    uint64_t side;

    Zobrist() {
        uint64_t seed = 0x9E3779B97F4A7C15ULL;
        auto next = [&seed]() {  // splitmix64
            uint64_t z = (seed += 0x9E3779B97F4A7C15ULL);
            z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
            z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
            return z ^ (z >> 31);
        };
        for (auto& row : piece) for (auto& k : row) k = next();
        for (auto& k : castling) k = next();
        for (auto& k : epFile) k = next();
        side = next();

        for (int s = 0; s < 64; s++) CASTLE_MASK[s] = 15;
        CASTLE_MASK[makeSquare(4, 0)] &= ~(WHITE_OO | WHITE_OOO);  // e1
        CASTLE_MASK[makeSquare(7, 0)] &= ~WHITE_OO;                // h1
        CASTLE_MASK[makeSquare(0, 0)] &= ~WHITE_OOO;               // a1
        CASTLE_MASK[makeSquare(4, 7)] &= ~(BLACK_OO | BLACK_OOO);  // e8
        CASTLE_MASK[makeSquare(7, 7)] &= ~BLACK_OO;                // h8
        CASTLE_MASK[makeSquare(0, 7)] &= ~BLACK_OOO;               // a8
    }
};
static const Zobrist Z;

// ---------------------------------------------------------------------------
// Setup / FEN
// ---------------------------------------------------------------------------

const char* Board::START_FEN = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";

Board::Board() {
    history_.reserve(512);
    setFen(START_FEN);
}

void Board::clear() {
    for (auto& p : squares_) p = EMPTY;
    for (auto& bb : byPiece_) bb = 0;
    byColor_[WHITE] = byColor_[BLACK] = 0;
    side_ = WHITE;
    castling_ = 0;
    ep_ = NO_SQUARE;
    halfmove_ = 0;
    fullmove_ = 1;
    kingSq_[0] = kingSq_[1] = NO_SQUARE;
    history_.clear();
}

bool Board::setFen(const std::string& fen) {
    std::istringstream in(fen);
    std::string placement, side, castling = "-", ep = "-";
    int half = 0, full = 1;
    if (!(in >> placement >> side)) return false;
    in >> castling >> ep >> half >> full;

    Board saved = *this;
    clear();
    int file = 0, rank = 7;
    for (char c : placement) {
        if (c == '/') { rank--; file = 0; continue; }
        if (c >= '1' && c <= '8') { file += c - '0'; continue; }
        Piece p = pieceFromChar(c);
        if (p == EMPTY || !onBoard(file, rank)) { *this = saved; return false; }
        putPiece(makeSquare(file, rank), p);
        file++;
    }
    if (kingSq_[WHITE] == NO_SQUARE || kingSq_[BLACK] == NO_SQUARE) { *this = saved; return false; }

    side_ = (side == "b") ? BLACK : WHITE;
    for (char c : castling) {
        if (c == 'K') castling_ |= WHITE_OO;
        if (c == 'Q') castling_ |= WHITE_OOO;
        if (c == 'k') castling_ |= BLACK_OO;
        if (c == 'q') castling_ |= BLACK_OOO;
    }
    ep_ = (ep == "-") ? NO_SQUARE : parseSquare(ep);
    halfmove_ = half;
    fullmove_ = full < 1 ? 1 : full;
    hash_ = computeHash();
    return true;
}

std::string Board::fen() const {
    std::string s;
    for (int rank = 7; rank >= 0; rank--) {
        int empty = 0;
        for (int file = 0; file < 8; file++) {
            Piece p = squares_[makeSquare(file, rank)];
            if (p == EMPTY) { empty++; continue; }
            if (empty) { s += char('0' + empty); empty = 0; }
            s += PIECE_CHARS[p];
        }
        if (empty) s += char('0' + empty);
        if (rank) s += '/';
    }
    s += side_ == WHITE ? " w " : " b ";
    std::string c;
    if (castling_ & WHITE_OO) c += 'K';
    if (castling_ & WHITE_OOO) c += 'Q';
    if (castling_ & BLACK_OO) c += 'k';
    if (castling_ & BLACK_OOO) c += 'q';
    s += c.empty() ? "-" : c;
    s += ' ';
    s += ep_ == NO_SQUARE ? "-" : squareName(ep_);
    s += ' ' + std::to_string(halfmove_) + ' ' + std::to_string(fullmove_);
    return s;
}

uint64_t Board::computeHash() const {
    uint64_t h = 0;
    for (int s = 0; s < 64; s++)
        if (squares_[s] != EMPTY) h ^= Z.piece[squares_[s]][s];
    h ^= Z.castling[castling_];
    if (ep_ != NO_SQUARE) h ^= Z.epFile[fileOf(ep_)];
    if (side_ == BLACK) h ^= Z.side;
    return h;
}

std::string Board::pretty() const {
    std::string out;
    for (int rank = 7; rank >= 0; rank--) {
        out += char('1' + rank);
        out += ' ';
        for (int file = 0; file < 8; file++) {
            Piece p = squares_[makeSquare(file, rank)];
            out += p == EMPTY ? '.' : PIECE_CHARS[p];
            out += ' ';
        }
        out += '\n';
    }
    out += "  a b c d e f g h\n";
    return out;
}

// ---------------------------------------------------------------------------
// Piece placement (keeps king squares and the hash up to date)
// ---------------------------------------------------------------------------

void Board::putPiece(Square s, Piece p) {
    squares_[s] = p;
    byPiece_[p] |= bit(s);
    byColor_[colorOf(p)] |= bit(s);
    hash_ ^= Z.piece[p][s];
    if (typeOf(p) == KING) kingSq_[colorOf(p)] = s;
}

void Board::removePiece(Square s) {
    Piece p = squares_[s];
    byPiece_[p] &= ~bit(s);
    byColor_[colorOf(p)] &= ~bit(s);
    hash_ ^= Z.piece[p][s];
    squares_[s] = EMPTY;
}

void Board::movePiece(Square from, Square to) {
    Piece p = squares_[from];
    removePiece(from);
    putPiece(to, p);
}

// ---------------------------------------------------------------------------
// Make / undo
// ---------------------------------------------------------------------------

void Board::makeMove(const Move& m) {
    StateInfo st{m, EMPTY, castling_, ep_, halfmove_, hash_};
    const Color us = side_;
    const Piece moving = squares_[m.from];

    // Take the old castling / en-passant state out of the hash
    hash_ ^= Z.castling[castling_];
    if (ep_ != NO_SQUARE) hash_ ^= Z.epFile[fileOf(ep_)];

    // Captures
    if (m.isEnPassant()) {
        Square capSq = m.to + (us == WHITE ? -8 : 8);  // the pawn sits behind the target square
        st.captured = squares_[capSq];
        removePiece(capSq);
    } else if (squares_[m.to] != EMPTY) {
        st.captured = squares_[m.to];
        removePiece(m.to);
    }

    movePiece(m.from, m.to);

    if (m.isPromotion()) {
        removePiece(m.to);
        putPiece(m.to, makePiece(us, PieceType(m.promotion)));
    }

    if (m.isCastle()) {
        if (m.to > m.from) movePiece(m.to + 1, m.to - 1);  // king side: h-rook to f
        else movePiece(m.to - 2, m.to + 1);                 // queen side: a-rook to d
    }

    castling_ &= CASTLE_MASK[m.from] & CASTLE_MASK[m.to];

    // Only set the en-passant square when an enemy pawn could actually capture.
    // (That keeps the FEN/hash identical for positions that are truly the same,
    // which makes repetition detection correct.)
    ep_ = NO_SQUARE;
    if (m.flags & FLAG_DOUBLE) {
        Piece enemyPawn = makePiece(~us, PAWN);
        int f = fileOf(m.to);
        if ((f > 0 && squares_[m.to - 1] == enemyPawn) || (f < 7 && squares_[m.to + 1] == enemyPawn))
            ep_ = (m.from + m.to) / 2;
    }

    hash_ ^= Z.castling[castling_];
    if (ep_ != NO_SQUARE) hash_ ^= Z.epFile[fileOf(ep_)];

    halfmove_ = (typeOf(moving) == PAWN || st.captured != EMPTY) ? 0 : halfmove_ + 1;
    if (us == BLACK) fullmove_++;
    side_ = ~us;
    hash_ ^= Z.side;

    history_.push_back(st);
}

void Board::undoMove() {
    if (history_.empty()) return;
    const StateInfo st = history_.back();
    history_.pop_back();
    const Move& m = st.move;

    side_ = ~side_;
    const Color us = side_;
    if (us == BLACK) fullmove_--;

    if (m.isPromotion()) {
        removePiece(m.to);
        putPiece(m.to, makePiece(us, PAWN));
    }
    movePiece(m.to, m.from);

    if (m.isCastle()) {
        if (m.to > m.from) movePiece(m.to - 1, m.to + 1);
        else movePiece(m.to + 1, m.to - 2);
    }

    if (st.captured != EMPTY) {
        Square capSq = m.isEnPassant() ? m.to + (us == WHITE ? -8 : 8) : m.to;
        putPiece(capSq, st.captured);
    }

    castling_ = st.castling;
    ep_ = st.ep;
    halfmove_ = st.halfmove;
    hash_ = st.hash;  // put/remove changed it; restore the exact saved value
}

// ---------------------------------------------------------------------------
// Game end
// ---------------------------------------------------------------------------

bool Board::isRepetition(int times) const {
    int count = 0;
    const int n = (int)history_.size();
    // history_[i].hash is the position BEFORE move i. Same side to move -> step 2.
    // Positions before the last capture/pawn move can't repeat, so stop at halfmove_.
    for (int i = n - 2; i >= 0 && i >= n - halfmove_; i -= 2)
        if (history_[i].hash == hash_ && ++count >= times) return true;
    return false;
}

bool Board::insufficientMaterial() const {
    for (Color c : {WHITE, BLACK})
        if (pieces(c, PAWN) | pieces(c, ROOK) | pieces(c, QUEEN)) return false;
    int minors = popcount(pieces(WHITE, KNIGHT) | pieces(WHITE, BISHOP) |
                          pieces(BLACK, KNIGHT) | pieces(BLACK, BISHOP));
    return minors <= 1;
}

bool Board::isDrawByRule() const {
    return halfmove_ >= 100 || isRepetition(2) || insufficientMaterial();
}

GameStatus Board::status() {
    MoveList moves;
    generateLegalMoves(moves);
    if (moves.empty()) return inCheck() ? GameStatus::Checkmate : GameStatus::Stalemate;
    if (insufficientMaterial()) return GameStatus::DrawInsufficient;
    if (halfmove_ >= 100) return GameStatus::DrawFiftyMove;
    if (isRepetition(2)) return GameStatus::DrawRepetition;
    return GameStatus::Ongoing;
}

// ---------------------------------------------------------------------------
// Notation
// ---------------------------------------------------------------------------

std::string Board::toUci(const Move& m) {
    std::string s = squareName(m.from) + squareName(m.to);
    if (m.isPromotion()) s += " pnbrqk"[m.promotion];
    return s;
}

bool Board::parseUci(const std::string& uci, Move& out) {
    MoveList moves;
    generateLegalMoves(moves);
    for (const Move& m : moves)
        if (toUci(m) == uci) { out = m; return true; }
    return false;
}

std::string Board::toSan(const Move& m) {
    std::string s;
    const Piece p = squares_[m.from];
    const PieceType t = typeOf(p);

    if (m.isCastle()) {
        s = m.to > m.from ? "O-O" : "O-O-O";
    } else if (t == PAWN) {
        if (m.isCapture()) { s += char('a' + fileOf(m.from)); s += 'x'; }
        s += squareName(m.to);
        if (m.isPromotion()) { s += '='; s += " PNBRQK"[m.promotion]; }
    } else {
        s += " PNBRQK"[t];
        // Disambiguate if another piece of the same kind can reach the same square
        MoveList moves;
        generateLegalMoves(moves);
        bool ambiguous = false, sameFile = false, sameRank = false;
        for (const Move& o : moves) {
            if (o.to != m.to || o.from == m.from || squares_[o.from] != p) continue;
            ambiguous = true;
            if (fileOf(o.from) == fileOf(m.from)) sameFile = true;
            if (rankOf(o.from) == rankOf(m.from)) sameRank = true;
        }
        if (ambiguous) {
            if (!sameFile) s += char('a' + fileOf(m.from));
            else if (!sameRank) s += char('1' + rankOf(m.from));
            else s += squareName(m.from);
        }
        if (m.isCapture()) s += 'x';
        s += squareName(m.to);
    }

    makeMove(m);
    if (inCheck()) {
        MoveList replies;
        generateLegalMoves(replies);
        s += replies.empty() ? '#' : '+';
    }
    undoMove();
    return s;
}

// ---------------------------------------------------------------------------
// Perft
// ---------------------------------------------------------------------------

uint64_t Board::perft(int depth) {
    MoveList moves;
    generateLegalMoves(moves);
    if (depth <= 1) return depth == 1 ? moves.size() : 1;
    uint64_t nodes = 0;
    for (const Move& m : moves) {
        makeMove(m);
        nodes += perft(depth - 1);
        undoMove();
    }
    return nodes;
}
