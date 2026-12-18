// server.cpp - a tiny HTTP server that serves the web board (web/) and exposes
// the engine as a JSON API. No external libraries: plain POSIX sockets.
//
// You shouldn't need to touch this file. The API, in case you want to:
//   GET  /api/state                        -> current game state
//   POST /api/new    fen=<FEN> (optional)  -> start a new game
//   POST /api/move   move=e2e4             -> play a move (UCI notation, e.g. e7e8q)
//   GET  /api/engines                      -> names of the AI versions in engines.h (+ "Random")
//   POST /api/ai     engine=<name>&depth=4 -> that AI version plays a move
//   POST /api/undo   plies=2               -> take back moves
#include "server.h"

#include "board.h"
#include "engines.h"
#include "search.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <mutex>
#include <random>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace {

struct Game {
    Board board;
    std::vector<std::string> san;   // move list for display
    std::vector<std::string> uci;
    std::vector<std::string> fens = {Board::START_FEN};   // position before the first move, then after each move
    std::string lastAiInfo = "null";
    std::mutex mutex;
};
Game g_game;

std::string jsonEscape(const std::string& s) {
    std::string out;
    for (char c : s) {
        if (c == '"' || c == '\\') { out += '\\'; out += c; }
        else if ((unsigned char)c < 0x20) out += ' ';
        else out += c;
    }
    return out;
}

std::string jsonString(const std::string& s) { return "\"" + jsonEscape(s) + "\""; }

std::string jsonStringArray(const std::vector<std::string>& v) {
    std::string out = "[";
    for (size_t i = 0; i < v.size(); i++) out += (i ? "," : "") + jsonString(v[i]);
    return out + "]";
}

// Caller holds the mutex.
std::string stateJson(Game& g) {
    MoveList moves;
    g.board.generateLegalMoves(moves);
    std::vector<std::string> legal;
    for (const Move& m : moves) legal.push_back(Board::toUci(m));
    GameStatus status = g.board.status();

    std::ostringstream o;
    o << "{\"fen\":" << jsonString(g.board.fen())
      << ",\"turn\":\"" << (g.board.sideToMove() == WHITE ? 'w' : 'b') << "\""
      << ",\"legal\":" << jsonStringArray(legal)
      << ",\"status\":\"" << statusName(status) << "\""
      << ",\"inCheck\":" << (g.board.inCheck() ? "true" : "false")
      << ",\"moves\":" << jsonStringArray(g.san)
      << ",\"uciMoves\":" << jsonStringArray(g.uci)
      << ",\"fens\":" << jsonStringArray(g.fens)
      << ",\"lastMove\":" << (g.uci.empty() ? "null" : jsonString(g.uci.back()))
      << ",\"ai\":" << g.lastAiInfo
      << "}";
    return o.str();
}

void playMove(Game& g, const Move& m) {
    g.san.push_back(g.board.toSan(m));
    g.uci.push_back(Board::toUci(m));
    g.board.makeMove(m);
    g.fens.push_back(g.board.fen());
}

std::string urlDecode(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '+') out += ' ';
        else if (s[i] == '%' && i + 2 < s.size()) {
            out += char(std::strtol(s.substr(i + 1, 2).c_str(), nullptr, 16));
            i += 2;
        } else out += s[i];
    }
    return out;
}

std::map<std::string, std::string> parseForm(const std::string& body) {
    std::map<std::string, std::string> form;
    std::istringstream in(body);
    std::string pair;
    while (std::getline(in, pair, '&')) {
        size_t eq = pair.find('=');
        if (eq == std::string::npos) form[urlDecode(pair)] = "";
        else form[urlDecode(pair.substr(0, eq))] = urlDecode(pair.substr(eq + 1));
    }
    return form;
}

struct Response {
    int code = 200;
    std::string type = "application/json";
    std::string body;
};

Response error(int code, const std::string& msg) {
    return {code, "application/json", "{\"error\":" + jsonString(msg) + "}"};
}

const char* contentType(const std::string& path) {
    auto ends = [&](const char* ext) {
        size_t n = std::strlen(ext);
        return path.size() >= n && path.compare(path.size() - n, n, ext) == 0;
    };
    if (ends(".html")) return "text/html; charset=utf-8";
    if (ends(".css")) return "text/css; charset=utf-8";
    if (ends(".js")) return "text/javascript; charset=utf-8";
    if (ends(".svg")) return "image/svg+xml";
    if (ends(".png")) return "image/png";
    return "application/octet-stream";
}

Response handle(const std::string& method, const std::string& path, const std::string& body,
                const std::string& webDir) {
    auto form = parseForm(body);
    Game& g = g_game;

    if (path == "/api/state") {
        std::lock_guard<std::mutex> lock(g.mutex);
        return {200, "application/json", stateJson(g)};
    }
    if (path.rfind("/api/", 0) == 0 && path != "/api/engines" && method != "POST") return error(405, "use POST");

    if (path == "/api/new") {
        std::lock_guard<std::mutex> lock(g.mutex);
        std::string fen = form.count("fen") && !form["fen"].empty() ? form["fen"] : Board::START_FEN;
        Board fresh;
        if (!fresh.setFen(fen)) return error(400, "invalid FEN");
        g.board = fresh;
        g.san.clear();
        g.uci.clear();
        g.fens.assign(1, g.board.fen());
        g.lastAiInfo = "null";
        return {200, "application/json", stateJson(g)};
    }
    if (path == "/api/move") {
        std::lock_guard<std::mutex> lock(g.mutex);
        Move m;
        if (!g.board.parseUci(form["move"], m)) return error(400, "illegal move: " + form["move"]);
        playMove(g, m);
        return {200, "application/json", stateJson(g)};
    }
    if (path == "/api/engines") {
        std::string list = "[";
        for (const Engine& e : engines())
            list += "{\"name\":" + jsonString(e.name) + ",\"usesDepth\":" + (e.usesDepth ? "true" : "false") + "},";
        list += "{\"name\":\"Random\",\"usesDepth\":false}]";
        return {200, "application/json", "{\"engines\":" + list + "}"};
    }
    if (path == "/api/ai") {
        std::lock_guard<std::mutex> lock(g.mutex);
        SearchOptions opt;
        if (!form["depth"].empty()) opt.depth = std::atoi(form["depth"].c_str());
        std::string name = form["engine"].empty() ? (engines().empty() ? "Random" : engines()[0].name) : form["engine"];
        const Engine* engine = nullptr;
        for (const Engine& e : engines())
            if (name == e.name) engine = &e;
        if (!engine && name != "Random") return error(400, "unknown AI version: " + name + " (see engines.h)");

        MoveList legal;
        g.board.generateLegalMoves(legal);
        if (legal.empty()) return error(400, "no legal moves");
        SearchResult r;
        if (engine) {
            // Safety checks around the search, so a bug there shows up as a clear
            // message instead of a corrupted game.
            const Board before = g.board;
            r = engine->search(g.board, opt);
            if (g.board.fen() != before.fen() || g.board.plyCount() != before.plyCount()) {
                g.board = before;
                return error(500, name + " did not leave the board as it found it (a makeMove without "
                                  "its undoMove, or an extra undoMove). The board was restored and no AI move was played.");
            }
            if (r.hasMove) {
                const Move* match = nullptr;
                for (const Move& m : legal)
                    if (m == r.bestMove) match = &m;
                if (!match)
                    return error(500, name + " returned " + Board::toUci(r.bestMove) +
                                      ", which is not a legal move in this position, so it was not played.");
                r.bestMove = *match;  // use the generator's copy (correct flags)
            }
        }
        if (!r.hasMove) {
            // "Random" was chosen, or the search returned no move.
            static std::mt19937 rng{std::random_device{}()};
            r.bestMove = legal[int(rng() % unsigned(legal.size()))];
            r.hasMove = true;
            r.note = engine ? name + " returned no move, so this was a random move" : "random move";
        }
        std::ostringstream info;
        info << "{\"move\":" << jsonString(g.board.toSan(r.bestMove))
             << ",\"algorithm\":" << jsonString(name)
             << ",\"color\":\"" << (g.board.sideToMove() == WHITE ? 'w' : 'b') << "\""
             << ",\"depth\":" << (!engine ? 0 : r.depthReached > 0 ? r.depthReached : engine->usesDepth ? opt.depth : 0)
             << ",\"maxDepth\":" << (engine && engine->usesDepth ? opt.depth : 0) << ",\"score\":" << r.score
             << ",\"nodes\":" << r.nodes << ",\"timeMs\":" << r.timeMs
             << ",\"note\":" << jsonString(r.note) << "}";
        g.lastAiInfo = info.str();
        std::printf("AI %s: %s\n", name.c_str(), g.lastAiInfo.c_str());
        playMove(g, r.bestMove);
        return {200, "application/json", stateJson(g)};
    }
    if (path == "/api/undo") {
        std::lock_guard<std::mutex> lock(g.mutex);
        int plies = form["plies"].empty() ? 1 : std::atoi(form["plies"].c_str());
        for (int i = 0; i < plies && !g.san.empty(); i++) {
            g.board.undoMove();
            g.san.pop_back();
            g.uci.pop_back();
            g.fens.pop_back();
        }
        g.lastAiInfo = "null";
        return {200, "application/json", stateJson(g)};
    }
    if (path.rfind("/api/", 0) == 0) return error(404, "unknown endpoint");

    // Static files from the web directory
    if (method != "GET") return error(405, "method not allowed");
    std::string file = path == "/" ? "/index.html" : path;
    if (file.find("..") != std::string::npos) return error(403, "forbidden");
    std::ifstream in(webDir + file, std::ios::binary);
    if (!in) return {404, "text/plain", "not found"};
    std::ostringstream ss;
    ss << in.rdbuf();
    return {200, contentType(file), ss.str()};
}

void sendAll(int fd, const std::string& data) {
    size_t sent = 0;
    while (sent < data.size()) {
        ssize_t n = ::send(fd, data.data() + sent, data.size() - sent, 0);
        if (n <= 0) return;
        sent += size_t(n);
    }
}

void serveConnection(int fd, std::string webDir) {
    // Don't let an idle browser connection hang around forever.
    timeval tv{10, 0};
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);

    std::string req;
    char buf[8192];
    size_t headerEnd;
    while ((headerEnd = req.find("\r\n\r\n")) == std::string::npos) {
        ssize_t n = ::recv(fd, buf, sizeof buf, 0);
        if (n <= 0 || req.size() > 1 << 20) { ::close(fd); return; }
        req.append(buf, size_t(n));
    }

    std::istringstream head(req.substr(0, headerEnd));
    std::string method, target, version, line;
    head >> method >> target >> version;
    size_t contentLength = 0;
    while (std::getline(head, line)) {
        for (auto& c : line) if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
        if (line.rfind("content-length:", 0) == 0) contentLength = std::strtoul(line.c_str() + 15, nullptr, 10);
    }
    std::string body = req.substr(headerEnd + 4);
    while (body.size() < contentLength && body.size() < (1 << 20)) {
        ssize_t n = ::recv(fd, buf, sizeof buf, 0);
        if (n <= 0) break;
        body.append(buf, size_t(n));
    }

    std::string path = target.substr(0, target.find('?'));
    Response r = handle(method, path, body, webDir);

    const char* reason = r.code == 200 ? "OK" : r.code == 404 ? "Not Found" : "Error";
    std::ostringstream out;
    out << "HTTP/1.1 " << r.code << ' ' << reason << "\r\n"
        << "Content-Type: " << r.type << "\r\n"
        << "Content-Length: " << r.body.size() << "\r\n"
        << "Cache-Control: no-store\r\n"
        << "Connection: close\r\n\r\n"
        << r.body;
    sendAll(fd, out.str());
    ::close(fd);
}

}  // namespace

int runServer(int port, const std::string& webDir) {
    int server = ::socket(AF_INET, SOCK_STREAM, 0);
    if (server < 0) { std::perror("socket"); return 1; }
    int yes = 1;
    setsockopt(server, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(uint16_t(port));
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);  // only reachable from this computer
    if (::bind(server, (sockaddr*)&addr, sizeof addr) < 0) {
        std::perror("bind (is the port already in use? try --port 8081)");
        return 1;
    }
    if (::listen(server, 16) < 0) { std::perror("listen"); return 1; }

    std::printf("Chess engine running. Open http://localhost:%d in your browser.\n", port);
    std::printf("Serving the board from: %s   (Ctrl+C to stop)\n", webDir.c_str());
    std::fflush(stdout);

    while (true) {
        int client = ::accept(server, nullptr, nullptr);
        if (client < 0) continue;
        std::thread(serveConnection, client, webDir).detach();
    }
}
