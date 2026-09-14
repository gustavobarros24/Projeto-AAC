CXX := gcc
CXXFLAGS := -O3 -fopenmp -march=native

STREAM_1Kx10M_FLAGS  := -DNTIMES=20 -DSTREAM_ARRAY_SIZE=10240000
STREAM_1Kx100M_FLAGS := -DNTIMES=20 -DSTREAM_ARRAY_SIZE=102400000

SRC_DIR := src
BIN_DIR := bin

.PHONY: all flops clean

all: flops stream

flops:
	$(CXX) $(CXXFLAGS) -o $(BIN_DIR)/flops_bench $(SRC_DIR)/flops_bench.c

stream:
	$(CXX) $(CXXFLAGS) $(STREAM_1Kx10M_FLAGS)  -o $(BIN_DIR)/stream_1Kx10M  $(SRC_DIR)/stream_bench.c
	$(CXX) $(CXXFLAGS) $(STREAM_1Kx100M_FLAGS) -o $(BIN_DIR)/stream_1Kx100M $(SRC_DIR)/stream_bench.c

clean:
	rm -f bin/*
