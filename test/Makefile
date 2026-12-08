# Host-side tests for the rules engine (no GBA toolchain needed).
CXX ?= g++
ROOT := ..
SRC := $(ROOT)/src/engine/dd_game_core.cpp $(ROOT)/src/engine/dd_game_rules.cpp \
       $(ROOT)/src/engine/dd_ai.cpp $(ROOT)/src/engine/dd_decks.cpp $(ROOT)/src/card_db.cpp
CXXFLAGS := -std=c++17 -O1 -g -Wall -Wextra -Wno-unused-parameter -I$(ROOT)/include

sim: bin/sim
bin/sim: host_sim.cpp $(SRC) $(wildcard $(ROOT)/include/*.h)
	@mkdir -p bin
	$(CXX) $(CXXFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=undefined host_sim.cpp $(SRC) -o $@

.PHONY: sim
