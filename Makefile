# Build:   make            -> ./chess
# Run:     make run        -> open http://localhost:8080
# Test:    make test       -> perft checks of the move generator
# Debug:   make debug      -> ./chess-debug with sanitizers (catches out-of-bounds bugs)

CXX      ?= c++
CXXFLAGS ?= -std=c++17 -O3 -Wall -Wextra -Wno-unused-parameter
LDFLAGS  += -pthread

SRC  = $(wildcard src/*.cpp src/versions/*.cpp)
HDRS = $(wildcard src/*.h)

chess: $(SRC) $(HDRS)
	$(CXX) $(CXXFLAGS) -o $@ $(SRC) $(LDFLAGS)

chess-debug: $(SRC) $(HDRS)
	$(CXX) -std=c++17 -O1 -g -Wall -Wextra -Wno-unused-parameter -fsanitize=address,undefined -o $@ $(SRC) $(LDFLAGS)

run: chess
	./chess

test: chess
	./chess test

bench: chess
	./chess bench

debug: chess-debug

clean:
	rm -f chess chess-debug

.PHONY: run test bench debug clean
