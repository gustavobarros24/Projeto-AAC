#!/bin/sh
# Request 1 A100 GPU node and run validate_hw.sh on it.
#SBATCH --job-name=vhw_gpu
#SBATCH --nodes=1
#SBATCH --ntasks=1
#SBATCH --gpus-per-task=1
#SBATCH --exclusive
#SBATCH --partition=normal-a100-40  # or dev-a100-40
#SBATCH --account=f202500010hpcvlabuminhoG
#SBATCH --time=00:30:00
#SBATCH --output=out/validate_hw_gpu_%j.out

export PARTITION="gpu"

./validate_hw.sh
