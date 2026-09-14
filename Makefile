# Compiler
CXX := g++
NVCC := nvcc

# Compiler flags
CXXFLAGS := -std=c++17 -Wall -pedantic -fopenmp -D_ISOC23_SOURCE=0
NVCCFLAGS := -std=c++17 -O3 -arch=sm_70 -Xcompiler "-Wall -fopenmp" -Wno-deprecated-gpu-targets

# Aditional flags overrideable from CLI
ADD_CXXFLAGS ?= -O3 -flto -funroll-loops -ffast-math -march=native
# Consider -Ofast instead of -O3 for more aggressive optimizations (may break strict compliance)

# x86 AMD EPYC 7742 optimized flags
# ADD_CXXFLAGS ?= -O3 -flto -march=znver2 -funroll-loops

# ARM A64FX (SVE512) optimized flags
# ADD_CXXFLAGS ?= -O3 -flto -march=armv8.2-a+sve -msve-vector-bits=512

CXXFLAGS += $(ADD_CXXFLAGS)

# Directories
SRC_DIR  := src
BIN_DIR  := bin
TEST_DIR := tests

# Run defaults (override from CLI)
#   make run PROG=jacobi-original ARGS="512 512 512 10" THREADS=12
PROG    ?= jacobi
ARGS    ?= 512 512 512 10
# THREADS: {ARM: 38, x86: 8}
THREADS ?= 38

# OpenMP thread affinity settings (for optimal NUMA performance on x86 dual-socket)
# OMP_PROC_BIND: spread = distribute threads across sockets (better memory bandwidth)
#                close  = keep threads close together (better cache sharing)
# OMP_PLACES:    cores  = one thread per physical core
#PROC_BIND := spread
#PLACES    := cores

# Sources and respective binaries
SRC  := $(wildcard $(SRC_DIR)/*.cpp)
CU_SRC := $(wildcard $(SRC_DIR)/*.cu)

BINS := $(patsubst $(SRC_DIR)/%.cpp,$(BIN_DIR)/%,$(SRC))
CU_BINS := $(patsubst $(SRC_DIR)/%.cu,$(BIN_DIR)/%,$(CU_SRC))

# Test source and binaries
TEST_SRC  := $(wildcard $(TEST_DIR)/*.cpp)
TEST_BINS := $(patsubst $(TEST_DIR)/%.cpp,$(BIN_DIR)/%,$(TEST_SRC))

# Target for `make run`
TARGET := $(BIN_DIR)/$(PROG)

all: dirs $(BINS) $(CU_BINS) $(TEST_BINS)

dirs:
	@mkdir -p $(BIN_DIR)

# Compile main source files
$(BIN_DIR)/%: $(SRC_DIR)/%.cpp | dirs
	$(CXX) $(CXXFLAGS) -o $@ $<

# Compile CUDA source files
$(BIN_DIR)/%: $(SRC_DIR)/%.cu | dirs
	$(NVCC) $(NVCCFLAGS) -o $@ $<

# Compile test source files
$(BIN_DIR)/%: $(TEST_DIR)/%.cpp | dirs
	$(CXX) $(CXXFLAGS) -I$(SRC_DIR) -o $@ $<

run: $(TARGET)
	@echo "Running $(TARGET) with OMP_NUM_THREADS=$(THREADS)"
	OMP_NUM_THREADS=$(THREADS) ./$(TARGET) $(ARGS)
# For x86 with thread affinity (uncomment and comment above):
#	@echo "Running $(TARGET) with OMP_NUM_THREADS=$(THREADS) PROC_BIND=$(PROC_BIND) PLACES=$(PLACES)"
#	OMP_NUM_THREADS=$(THREADS) OMP_PROC_BIND=$(PROC_BIND) OMP_PLACES=$(PLACES) ./$(TARGET) $(ARGS)

check: $(TEST_BINS)
	@for t in $(TEST_BINS); do echo "Running $$t"; $$t || exit 1; done

clean:
	rm -rf $(BIN_DIR)/*

rebuild: clean all

help:
	@echo "Makefile targets:"
	@echo "  all       - Build all binaries"
	@echo "  dirs      - Create necessary directories"
	@echo "  run       - Run the specified program (set PROG, THREADS, ARGS as needed)"
	@echo "  check     - Run all tests"
	@echo "  clean     - Remove all compiled binaries"
	@echo "  rebuild   - Force a clean build of all binaries"
	@echo "  help      - Show this help message"
	@echo
	@echo "Variables:"
	@echo "  PROG      - Program to run                   (default: \"${PROG}\")"
	@echo "  ARGS      - Arguments to pass to the program (default: \"${ARGS}\")"
	@echo "  THREADS   - Number of OpenMP threads         (default: ${THREADS})"

.PHONY: all dirs run check clean rebuild help
