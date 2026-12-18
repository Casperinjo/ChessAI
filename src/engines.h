// engines.h - the versions of your AI that the board and `./chess bench` can use.
//
// ============================================================================
//  YOURS TO EDIT. Each line in the list below is one AI version:
//
//      {"name shown in the board's menu", functionName},
//      {"name shown in the board's menu", functionName, false},   // no depth box
//
//  The optional third value says whether the version uses options.depth. Set it
//  to false for versions that decide their own depth (e.g. iterative deepening
//  on a time limit): the board then hides the depth box for that version.
//
//  The function must have the same signature as findBestMove:
//      SearchResult myVersion(Board& board, const SearchOptions& options);
//  Put each version in its own file in src/versions/ (copy TEMPLATE.cpp.txt
//  there), and declare it above the list so this file can see it.
//
//  "Random" is always available in the board's menu, you don't need to add it.
//  The first entry is the default. After editing: `make` and restart ./chess.
// ============================================================================
#pragma once

#include "search.h"

#include <vector>

using SearchFunction = SearchResult (*)(Board& board, const SearchOptions& options);

struct Engine {
    const char* name;
    SearchFunction search;
    bool usesDepth = true;   // false: the board hides the depth box for this version
};

// Declare your other versions here:
SearchResult minimaxVersion(Board& board, const SearchOptions& options);   // versions/minimax.cpp
SearchResult ids_alphabeta_version(Board& board, const SearchOptions& options);
SearchResult move_ordering_tt_version(Board& board, const SearchOptions& options);

inline const std::vector<Engine>& engines() {
    static const std::vector<Engine> list = {
        {"IDS + alpha-beta", ids_alphabeta_version, false},
        {"Minimax", minimaxVersion},
        {"Move Ordering + tt , move_ordering_tt_version, false"}
    };
    return list;
}
