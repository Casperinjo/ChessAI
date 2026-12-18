// main.cpp - command line entry point.
//
//   ./chess                       start the web board (http://localhost:8080)
//   ./chess --port 8081           ... on another port
//   ./chess test                  check move generation against known perft numbers
//   ./chess perft 5 [fen]         count leaf nodes (and time it)
//   ./chess divide 3 [fen]        perft split per root move (for debugging)
//   ./chess bench [depth]         run every AI version in engines.h on a few positions
#include "attacks.h"
#include "board.h"
#include "engines.h"
#include "search.h"
#include "server.h"

#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <sys/stat.h>

static double msSince(std::chrono::steady_clock::time_point t) {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count();
}

static std::string joinFen(int argc, char** argv, int from) {
    std::string fen;
    for (int i = from; i < argc; i++) fen += (i > from ? " " : "") + std::string(argv[i]);
    return fen.empty() ? Board::START_FEN : fen;
}

// Known-correct perft results (from the Chess Programming Wiki).
struct PerftCase { const char* name; const char* fen; int depth; uint64_t nodes; };
static const PerftCase PERFT_CASES[] = {
    {"start position", "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1", 5, 4865609},
    {"kiwipete (castling, pins, ep)", "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", 4, 4085603},
    {"position 3 (endgame, ep checks)", "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1", 5, 674624},
    {"position 4 (promotions)", "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1", 4, 422333},
    {"position 5", "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8", 4, 2103487},
    {"position 6", "r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10", 4, 3894594},
};

// Small positions to test one piece / rule at a time. Expected = {depth 1, 2, 3}.
struct UnitCase { const char* name; const char* fen; uint64_t nodes[3]; };
static const UnitCase UNIT_CASES[] = {
    {"king",                    "7k/8/8/8/3K4/8/8/8 w - - 0 1",            {8, 24, 191}},
    {"knight",                  "7k/8/8/8/3N4/8/8/K7 w - - 0 1",           {11, 31, 338}},
    {"bishop",                  "8/7k/8/8/3B4/8/8/K7 w - - 0 1",           {15, 57, 719}},
    {"rook",                    "7k/8/8/8/3R4/8/8/K7 w - - 0 1",           {17, 45, 786}},
    {"queen",                   "8/7k/8/8/3Q4/8/8/K7 w - - 0 1",           {29, 99, 2609}},
    {"pawn pushes + captures",  "7k/8/8/3p4/4P3/8/1P6/K7 w - - 0 1",       {6, 27, 163}},
    {"black pawn",              "7k/2p5/8/8/8/8/8/K7 b - - 0 1",           {5, 15, 96}},
    {"en passant",              "7k/8/8/3pP3/8/8/8/K7 w - d6 0 1",         {5, 19, 111}},
    {"promotion",               "7k/1P6/8/8/8/8/8/K7 w - - 0 1",           {7, 19, 220}},
    {"castling",                "4k3/8/8/8/8/8/8/R3K2R w KQ - 0 1",        {26, 112, 3189}},
    {"no castling through check","4k3/8/8/8/2b5/8/8/R3K2R w KQ - 0 1",     {23, 331, 8560}},
    {"getting out of check",    "4k3/8/8/8/8/8/4r3/4K3 w - - 0 1",         {3, 41, 126}},
    {"pinned piece",            "4k3/4r3/8/8/8/8/4B3/4K3 w - - 0 1",       {4, 64, 790}},
};

static int runTests() {
    int failed = 0;
    auto total = std::chrono::steady_clock::now();

    std::printf("-- One piece / rule at a time (perft depth 1, 2, 3) --\n");
    for (const auto& c : UNIT_CASES) {
        Board b;
        b.setFen(c.fen);
        std::string line;
        bool ok = true;
        for (int d = 1; d <= 3; d++) {
            uint64_t n = b.perft(d);
            if (n != c.nodes[d - 1]) ok = false;
            line += "  d" + std::to_string(d) + "=" + std::to_string(n) +
                    (n == c.nodes[d - 1] ? "" : " (expected " + std::to_string(c.nodes[d - 1]) + ")");
        }
        std::printf("%-26s %-4s%s\n", c.name, ok ? "OK" : "FAIL", line.c_str());
        if (!ok) { failed++; std::printf("    fen: %s\n", c.fen); }
    }

    std::printf("\n-- Standard perft positions --\n");
    for (const auto& c : PERFT_CASES) {
        Board b;
        b.setFen(c.fen);
        auto t = std::chrono::steady_clock::now();
        uint64_t n = b.perft(c.depth);
        bool ok = n == c.nodes;
        std::printf("%-34s depth %d: %10llu  expected %10llu  %s  (%.0f ms)\n", c.name, c.depth,
                    (unsigned long long)n, (unsigned long long)c.nodes, ok ? "OK" : "FAIL", msSince(t));
        if (!ok) { failed++; std::printf("    fen: %s\n", c.fen); }
    }
    std::printf("\n%s (%.1f s)\n", failed ? "SOME TESTS FAILED" : "All perft tests passed.", msSince(total) / 1000);
    return failed ? 1 : 0;
}

static void runBench(int depth) {
    const char* fens[] = {
        Board::START_FEN,
        "r1bqkb1r/pppp1ppp/2n2n2/4p2Q/2B1P3/8/PPPP1PPP/RNB1K1NR w KQkq - 4 4",  // mate in 1 (Qxf7#)
        "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
    };
    for (const Engine& engine : engines()) {
        if (engine.usesDepth) std::printf("== %s, max depth %d ==\n", engine.name, depth);
        else std::printf("== %s ==\n", engine.name);
        for (const char* fen : fens) {
            Board b;
            b.setFen(fen);
            SearchOptions options;
            options.depth = depth;
            SearchResult r = engine.search(b, options);
            if (!r.hasMove) r.note = std::string(engine.name) + " returned no move" + std::string(r.note.empty() ? "" : ": " + r.note);

            // Safety checks: the board must be unchanged and the move legal.
            Board fresh;
            fresh.setFen(fen);
            if (b.fen() != fresh.fen() || b.plyCount() != 0)
                r.note = "BOARD CHANGED BY THE SEARCH (unbalanced makeMove/undoMove). " + r.note;
            Move legalMove;
            std::string shown = "-";
            if (r.hasMove) {
                if (fresh.parseUci(Board::toUci(r.bestMove), legalMove)) shown = fresh.toSan(legalMove);
                else r.note = "ILLEGAL MOVE " + Board::toUci(r.bestMove) + ". " + r.note;
            }
            int shownDepth = r.depthReached > 0 ? r.depthReached : engine.usesDepth ? depth : 0;
            std::printf("  %-6s depth %2d  score %7d  nodes %10llu  %8.1f ms  %s\n", shown.c_str(), shownDepth,
                        r.score, (unsigned long long)r.nodes, r.timeMs, r.note.c_str());
        }
    }
}

static bool dirExists(const std::string& p) {
    struct stat st;
    return stat(p.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

int main(int argc, char** argv) {
    std::signal(SIGPIPE, SIG_IGN);  // a closed browser tab must not kill the server
    initAttacks();
    std::string cmd = argc > 1 ? argv[1] : "";

    if (cmd == "test") return runTests();

    if (cmd == "perft" || cmd == "divide") {
        int depth = argc > 2 ? std::atoi(argv[2]) : 4;
        Board b;
        if (!b.setFen(joinFen(argc, argv, 3))) { std::fprintf(stderr, "invalid FEN\n"); return 1; }
        auto t = std::chrono::steady_clock::now();
        uint64_t total = 0;
        if (cmd == "divide") {
            MoveList moves;
            b.generateLegalMoves(moves);
            for (const Move& m : moves) {
                b.makeMove(m);
                uint64_t n = depth > 1 ? b.perft(depth - 1) : 1;
                b.undoMove();
                std::printf("%s: %llu\n", Board::toUci(m).c_str(), (unsigned long long)n);
                total += n;
            }
        } else {
            total = b.perft(depth);
        }
        double ms = msSince(t);
        std::printf("nodes %llu  time %.0f ms  (%.1f M nodes/s)\n", (unsigned long long)total, ms,
                    total / (ms * 1000.0 + 1e-9));
        return 0;
    }

    if (cmd == "bench") {
        runBench(argc > 2 ? std::atoi(argv[2]) : 4);
        return 0;
    }

    // Default: run the web server
    int port = 8080;
    std::string webDir;
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        if (a == "--port" && i + 1 < argc) port = std::atoi(argv[++i]);
        else if (a == "--web" && i + 1 < argc) webDir = argv[++i];
        else if (a == "--help" || a == "-h") {
            std::printf("usage: chess [--port N] [--web DIR] | test | perft D [fen] | divide D [fen] | bench [depth]\n");
            return 0;
        }
    }
    if (webDir.empty()) {
        // Look for web/ next to the current directory, then next to the executable.
        std::string exe = argv[0];
        std::string exeDir = exe.find('/') == std::string::npos ? "." : exe.substr(0, exe.rfind('/'));
        webDir = dirExists("web") ? "web" : exeDir + "/web";
    }
    if (!dirExists(webDir)) {
        std::fprintf(stderr, "Can't find the web/ folder. Run from the project folder or pass --web <dir>.\n");
        return 1;
    }
    return runServer(port, webDir);
}
