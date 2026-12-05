# KOINESIS build (ENG-01 / REL-01). Works with Clang (macOS) and GCC (Linux,
# MinGW on Windows). The one-line equivalent from the integration directive:
#   cc -std=c11 -Wall -Wextra -Wpedantic -Werror -Iinclude src/*.c -lm -o koinesis

CC      ?= cc
CSTD    := -std=c11
WARN    := -Wall -Wextra -Wpedantic -Werror
OPT     ?= -O2
CFLAGS  ?=
INC     := -Iinclude
LDLIBS  := -lm

# Windows (MinGW-w64): use gcc and the .exe suffix automatically. The recipes
# need a POSIX sh, so run mingw32-make from Git Bash or MSYS2; from plain
# PowerShell use scripts/windows/build.ps1 instead.
ifeq ($(OS),Windows_NT)
  ifeq ($(origin CC),default)
    CC := gcc
  endif
  EXE ?= .exe
endif
EXE     ?=
BIN     := koinesis$(EXE)
BUILD   := build
RESULTS := results

SRC := src/rng.c src/data.c src/game.c src/brain.c src/evolution.c \
       src/experiment.c src/metrics.c src/pipeline.c src/demo.c src/cli.c
HDR := include/neuromorph_contracts.h $(wildcard src/*.h)

# Each test links exactly the modules it exercises. Several of Aya's tests
# replace RNG / game / evolution functions with controlled mocks, so they must
# NOT be linked against the real implementations of those functions.
CORE := src/rng.c src/data.c src/game.c src/brain.c
T_rng                := tests/test_rng.c src/rng.c
T_data               := tests/test_data.c src/data.c src/rng.c
T_partner            := tests/test_partner.c src/data.c src/rng.c
T_game               := tests/test_game.c $(CORE)
T_brain              := tests/test_brain.c $(CORE)
T_evolution          := tests/test_evolution.c src/evolution.c $(CORE)
T_evolution_isolated := tests/test_evolution_isolated.c
T_generation         := tests/test_generation.c src/evolution.c src/rng.c
T_experiment         := tests/test_experiment.c src/experiment.c src/rng.c
T_metrics            := tests/test_metrics.c src/metrics.c $(CORE)
T_pipeline           := tests/test_pipeline.c src/pipeline.c src/experiment.c \
                        src/metrics.c src/evolution.c $(CORE)

TESTS := rng data partner game brain evolution evolution_isolated generation \
         experiment metrics pipeline
TEST_BINS := $(addprefix $(BUILD)/test_,$(addsuffix $(EXE),$(TESTS)))

SAN := -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined

.PHONY: all test sanitize smoke baselines pilot-default experiments demo clean help

all: $(BIN)

$(BIN): $(SRC) $(HDR)
	$(CC) $(CSTD) $(WARN) $(OPT) $(CFLAGS) $(INC) $(SRC) $(LDLIBS) -o $@

$(BUILD):
	mkdir -p $(BUILD)

$(RESULTS):
	mkdir -p $(RESULTS)

$(BUILD)/test_%$(EXE): $(HDR) $(SRC) tests/test_%.c | $(BUILD)
	$(CC) $(CSTD) $(WARN) -O0 -g $(CFLAGS) $(INC) $(T_$*) $(LDLIBS) -o $@

test: $(TEST_BINS)
	@set -e; for t in $(TEST_BINS); do echo "== $$t"; ./$$t; done; \
	echo "ALL $(words $(TEST_BINS)) TEST PROGRAMS PASSED"

# AddressSanitizer + UndefinedBehaviorSanitizer (Clang/GCC on macOS/Linux;
# Windows requires llvm-mingw Clang, not MinGW GCC). LeakSanitizer is unsupported on Apple arm64:
# use `leaks --atExit -- ./koinesis ...` there instead.
sanitize: | $(BUILD)
	@set -e; for t in $(TESTS); do \
	  echo "== asan+ubsan test_$$t"; \
	  $(CC) $(CSTD) $(WARN) $(SAN) $(INC) $$($(MAKE) -s --no-print-directory print-T_$$t) $(LDLIBS) -o $(BUILD)/san_$$t; \
	  ./$(BUILD)/san_$$t > $(BUILD)/san_$$t.log; done; \
	$(CC) $(CSTD) $(WARN) $(SAN) $(INC) $(SRC) $(LDLIBS) -o $(BUILD)/koinesis_san; \
	./$(BUILD)/koinesis_san --topology restricted --train-noise 0.10 --seed 7 --generations 25 --log-every 5 --quiet --out $(BUILD)/san_run.csv --detail $(BUILD)/san_detail.csv; \
	./$(BUILD)/koinesis_san --demo --generations 20 --games 8 > $(BUILD)/san_demo.log; \
	./$(BUILD)/koinesis_san --baselines > $(BUILD)/san_baselines.log; \
	./$(BUILD)/koinesis_san --topology mixed --seed 3 --generations 4 --games 4 --quiet --save $(BUILD)/san_pop.txt; \
	./$(BUILD)/koinesis_san --inspect $(BUILD)/san_pop.txt > $(BUILD)/san_inspect.log; \
	mkdir -p $(BUILD)/san_sweep; \
	./$(BUILD)/koinesis_san --sweep --generations 3 --games 4 --log-every 1 --quiet --out-dir $(BUILD)/san_sweep; \
	echo "SANITIZER BUILDS AND RUNS CLEAN"

print-T_%:
	@echo $(T_$*)

# Integration directive smoke command.
smoke: $(BIN)
	./$(BIN) --topology mixed --train-noise 0.10 --seed 42 --generations 2 --out smoke.csv

baselines: $(BIN) | $(RESULTS)
	./$(BIN) --baselines --seed 42 --out $(RESULTS)/baselines.csv

# Preregistered pilot defaults (120 generations, 32 games/role): recorded
# because they failed the learning gate; see DECISIONS.md D-03.
pilot-default: $(BIN)
	mkdir -p $(RESULTS)/protocol_default_g120
	./$(BIN) --sweep --generations 120 --games 32 --log-every 20 --out-dir $(RESULTS)/protocol_default_g120

# Main experiment (DECISIONS.md D-04): 20000 generations, 64 games/role.
experiments: $(BIN)
	mkdir -p $(RESULTS)/main_g20000
	./$(BIN) --sweep --generations 20000 --games 64 --log-every 1000 --out-dir $(RESULTS)/main_g20000

demo: $(BIN)
	./$(BIN) --demo --topology mixed --train-noise 0.10 --seed 42 --generations 20000

clean:
	rm -rf $(BUILD) $(BIN) smoke.csv

help:
	@echo "targets: all test sanitize smoke baselines pilot-default experiments demo clean"
