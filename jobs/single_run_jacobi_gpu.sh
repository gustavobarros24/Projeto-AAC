#!/bin/sh
# Request 1 GPU node and single run Jacobi on it.
#SBATCH --job-name=srj_gpu
#SBATCH --nodes=1
#SBATCH --ntasks=128
#SBATCH --gpus=1
#SBATCH --exclusive
#SBATCH --partition=normal-a100-40  # or dev-a100-40
#SBATCH --account=f202500010hpcvlabuminhoG
#SBATCH --time=00:05:00
#SBATCH --output=out/single_run_jacobi_gpu_%j.out

# INFO run this job from the parent directory with:
# $ sbatch jobs/single_run_jacobi_gpu.sh

# `make run` arguments
export PROG="jacobi"
export ARGS="1024 1024 1024 10"
export THREADS=128

# Load necessary modules
module load GCC/13.2.0

# Force recompilation
make rebuild

# Run the program
make run PROG="${PROG}" ARGS="${ARGS}" THREADS="${THREADS}"
