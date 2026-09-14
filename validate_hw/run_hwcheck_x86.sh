#!/bin/sh
# Request 1 x86 node and run validate_hw.sh on it.
#SBATCH --job-name=vhw_x86
#SBATCH --nodes=1
#SBATCH --ntasks=128
#SBATCH --cpus-per-task=1
#SBATCH --exclusive
#SBATCH --partition=normal-x86  # or dev-x86
#SBATCH --account=f202500010hpcvlabuminhox
#SBATCH --time=00:30:00
#SBATCH --output=out/validate_hw_x86_%j.out

export PARTITION="x86"

./validate_hw.sh
