#!/bin/sh
# Request 1 x86 node and single run Jacobi on it.
#SBATCH --job-name=srj_x86
#SBATCH --nodes=1
#SBATCH --ntasks=128
#SBATCH --cpus-per-task=1
#SBATCH --exclusive
#SBATCH --partition=normal-x86  # or dev-x86
#SBATCH --account=f202500010hpcvlabuminhox
#SBATCH --time=00:05:00
#SBATCH --output=out/single_run_jacobi_x86_%j.out

# INFO run this job from the parent directory with:
# $ sbatch jobs/single_run_jacobi_x86.sh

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
