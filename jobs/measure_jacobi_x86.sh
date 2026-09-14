#!/bin/sh
# Request 1 x86 node and measure Jacobi on it.
#SBATCH --job-name=mj_x86
#SBATCH --nodes=1
#SBATCH --ntasks=128
#SBATCH --cpus-per-task=1
#SBATCH --exclusive
#SBATCH --partition=normal-x86  # or dev-x86
#SBATCH --account=f202500010hpcvlabuminhox
#SBATCH --time=00:10:00
#SBATCH --output=out/measure_jacobi_x86_%j.out

# INFO run this job from the parent directory with:
# $ sbatch jobs/measure_jacobi_x86.sh

export PARTITION="x86"

# Number of runs
export N=10

# `make run` arguments INFO adjust these
export PROG="jacobi-x86"

# 10x10x10
# export ARGS="10 10 10 100"
# export THREADS=1

# 68x68x68
# export ARGS="68 68 68 100"
# export THREADS=16

# 1024x1024x1024
export ARGS="1024 1024 1024 10"
export THREADS=8

# Parition-specific compiler flags
export ADD_CXXFLAGS="-O3 -flto -march=znver2 -funroll-loops"

# Output directory
# shellcheck disable=SC2155
export OUTPUT_DIR="out/jacobi_${PARTITION}_$(echo "${ARGS}" | tr ' ' '_')_${THREADS}threads"

# Set perf stat events
export EVENTS="instructions,cycles,branch-misses,cache-references,cache-misses,stalled-cycles-backend,stalled-cycles-frontend,\
amd_l3/l3_accesses/,amd_l3/l3_misses/,\
dram_channel_data_controller_0,dram_channel_data_controller_1,dram_channel_data_controller_2,dram_channel_data_controller_3,\
dram_channel_data_controller_4,dram_channel_data_controller_5,dram_channel_data_controller_6,dram_channel_data_controller_7"

# Load necessary modules
module load GCC/13.2.0
module load Python/3.11.5-GCCcore-13.2.0

# Run the measurement script
./measure.sh
