#!/bin/sh
# Request 1 GPU node and measure Jacobi on it.
#SBATCH --job-name=mj_gpu
#SBATCH --nodes=1
#SBATCH --ntasks=128
#SBATCH --gpus=1
#SBATCH --exclusive
#SBATCH --partition=normal-a100-40  # or dev-a100-40
#SBATCH --account=f202500010hpcvlabuminhoG
#SBATCH --time=00:10:00
#SBATCH --output=out/measure_jacobi_gpu_%j.out

# INFO run this job from the parent directory with:
# $ sbatch jobs/measure_jacobi_gpu.sh

export PARTITION="gpu"

# Number of runs
export N=10

# `make run` arguments INFO adjust these
export PROG="jacobi"
export ARGS="1024 1024 1024 10"
export THREADS=128

# Output directory
# shellcheck disable=SC2155
export OUTPUT_DIR="out/jacobi_${PARTITION}_$(echo "${ARGS}" | tr ' ' '_')_${THREADS}threads"

# Set perf stat events
export EVENTS="instructions,cycles,branch-misses,cache-references,cache-misses,stalled-cycles-backend,stalled-cycles-frontend"

# Set ncu metrics
export METRICS="sm__inst_executed.sum,sm__cycles_active.avg,smsp__inst_executed_pipe_fp32.sum,smsp__inst_executed_pipe_fp64.sum,dram__bytes_read.sum,dram__bytes_write.sum,l2_tex__t_bytes.sum,sm__warps_active.avg,sm__warps_stalled.sum"

# Load necessary modules
module load GCC/13.2.0
module load Python/3.11.5-GCCcore-13.2.0
module load CUDA/12.9.1

# Run the measurement script
./measure.sh
