#!/bin/sh
# Request 1 ARM node and run validate_hw.sh on it.
#SBATCH --job-name=vhw_arm
#SBATCH --nodes=1
#SBATCH --ntasks=48
#SBATCH --cpus-per-task=1
#SBATCH --exclusive
#SBATCH --partition=normal-arm  # or dev-arm
#SBATCH --account=f202500010hpcvlabuminhoa
#SBATCH --time=00:30:00
#SBATCH --output=out/validate_hw_arm_%j.out

export PARTITION="arm"

./validate_hw.sh
