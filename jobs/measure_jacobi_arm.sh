#!/bin/sh
# Request 1 ARM node and measure Jacobi on it.
#SBATCH --job-name=mj_arm
#SBATCH --nodes=1
#SBATCH --ntasks=48
#SBATCH --cpus-per-task=1
#SBATCH --exclusive
#SBATCH --partition=normal-arm  # or dev-arm
#SBATCH --account=f202500010hpcvlabuminhoa
#SBATCH --time=00:10:00
#SBATCH --output=out/measure_jacobi_arm_%j.out

# INFO run this job from the parent directory with:
# $ sbatch jobs/measure_jacobi_arm.sh

export PARTITION="arm"

# Number of runs
export N=10

# `make run` arguments INFO adjust these
export PROG="jacobi-arm"

# 10x10x10
# export ARGS="10 10 10 100"
# export THREADS=1

# 68x68x68
# export ARGS="68 68 68 100"
# export THREADS=14

# 1024x1024x1024
export ARGS="1024 1024 1024 100"
export THREADS=38

# Parition-specific compiler flags
export ADD_CXXFLAGS="-O3 -flto -march=armv8.2-a+sve -msve-vector-bits=512"

# Output directory
# shellcheck disable=SC2155
export OUTPUT_DIR="out/jacobi_${PARTITION}_$(echo "${ARGS}" | tr ' ' '_')_${THREADS}threads"

# Set perf stat events
export EVENTS="instructions,cycles,branch-misses,cache-references,cache-misses,stalled-cycles-backend,stalled-cycles-frontend,\
sve_inst_retired,sve_ld_gather_spec,sve_st_scatter_spec,sve_ldff_spec,sve_pred_spec"

# Load necessary modules
module load GCC/13.2.0
module load Python/3.11.5-GCCcore-13.2.0

# Run the measurement script
./measure.sh
