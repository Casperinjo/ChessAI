# Chess AI (C++)

A C++ chess engine skeleton with a finished drag-and-drop board in the browser.

Everything is done except the AI: the board, the web server, and bitboard move
generation (verified with perft). **The search in `src/search.cpp` is empty for you to write.**

## Build and run (macOS)

You need Apple's command line tools (`xcode-select --install` if `make` isn't found). There are no other dependencies.

```sh
make          # builds ./chess
./chess       # starts the engine, then open http://localhost:8080
```

`./chess --port 8081` uses another port. Stop it with Ctrl+C. After changing C++ code: Ctrl+C, `make`, `./chess`, and reload the page.

## What's in it

| File | Status | What it does |
|---|---|---|
| `src/search.cpp` | **your part** | `evaluate()`, `minimax()`, `alphaBeta()`, `orderMoves()`, `findBestMove()` |
| `src/versions/` | **your part** | One `.cpp` per extra AI version (start from `TEMPLATE.cpp.txt`) |
| `src/engines.h` | **yours to edit** | The list of AI versions the board and `./chess bench` can choose from |
| `src/types.h` | done | Squares, pieces, `Move`, `MoveList` |
| `src/bitboard.h` | done | `Bitboard` (uint64_t), `bit`, `popcount`, `lsb`, `popLsb`, file/rank masks, debug printing |
| `src/attacks.h` | done | Attack bitboards per piece (`knightAttacks(sq)`, `rookAttacks(sq, occupied)`, ...) |
| `src/movegen.cpp` | done | Attack tables, legal move generation with bitboards, check detection |
| `src/board.h/.cpp` | done | Bitboards per piece and color (kept in sync with a 64-square array), FEN, `makeMove`/`undoMove`, Zobrist hash, checkmate/draw detection, SAN, perft |
| `src/search.h` | done | The AI's interface (`SearchOptions`, `SearchResult`, score constants) |
| `src/server.cpp` | done | Small HTTP server: serves `web/` and the JSON API the board uses |
| `src/main.cpp` | done | Command line: server, `test`, `perft`, `divide`, `bench` |
| `web/` | done | The board: drag-and-drop or click-to-move, promotion picker, undo, flip, FEN loading, AI stats |

## Your part: `src/search.cpp`

`evaluate`, `minimax`, `alphaBeta`, `orderMoves` and `findBestMove` are empty.
While `findBestMove()` returns no move, the server plays a random legal move for the
AI, so you can already play against it.

The Board API you'll use: `sideToMove()`, `generateLegalMoves(list)`, `makeMove(m)`,
`undoMove()`, `inCheck()`, `isDrawByRule()`, `at(sq)`, `pieces(color, type)` and `hash()`.

**Several versions:** put each version in its own file in `src/versions/` (copy
`src/versions/TEMPLATE.cpp.txt`; every `.cpp` there is built automatically), then add
one line per version to the list in `src/engines.h`,
`{"name in the menu", functionName},`, where the function has the same signature as
`findBestMove`. The board then lets you pick a version (and depth) for White and Black
separately, so versions can play each other. "Random" is always in the menu.

**`./chess bench [depth]`** runs every version in `engines.h` on a few
positions (one is a mate in 1) and prints move, score, node count and time. The web
panel shows the same numbers after each AI move.

## Conventions

- Squares: `square = rank * 8 + file`, a1 = 0, h1 = 7, a8 = 56, h8 = 63. Bit i of a bitboard is square i.
- `board.pieces(WHITE, KNIGHT)`, `board.pieces(BLACK)` and `board.occupied()` give bitboards
  (`popcount()` counts pieces); `board.at(square)` gives the piece on one square.
- Scores (`search.h`): centipawns from white's point of view (positive = good for white).
  `MATE_SCORE` and `INF` are defined there.
- `board.makeMove(m)` / `board.undoMove()` must be paired. `undoMove()` restores
  everything, including castling rights, en passant and the hash.
- `board.hash()` is a 64-bit Zobrist key of the position, if you get to transposition tables.

## Other commands

```sh
make test                 # perft checks of the move generator (all should say OK)
./chess perft 5 [fen]     # count positions to depth 5 and print speed (nodes/s)
make debug                # ./chess-debug, built with address/undefined-behaviour sanitizers
                          # (run ./chess-debug test to catch out-of-bounds bugs)
```

## Credits

Piece images: "cburnett" set by Colin M. L. Burnett, CC BY-SA 3.0, via the lichess project.
