#!/bin/bash
# Run on a Deucalion compute node to inspect hardware and (optionally) run microbenchmarks.
# shellcheck disable=SC2155

# Set strict error handling
set -euo pipefail

echo "===================================="
echo " Deucalion Hardware Validation"
echo " Partition: ${PARTITION:-unknown}"
echo " Host: $(hostname)"
echo " Date: $(date)"
echo "==================================="

# Load modules to avoid relying on binaries
echo
echo "== Loading modules =="
echo "Loading module: GCC/13.3.0"
module load --ignore_cache GCC/13.3.0 &>/dev/null \
    || echo "GCC module not available"

echo "Loading module: numactl/2.0.19-GCCcore-14.2.0"
module load --ignore_cache numactl/2.0.19-GCCcore-14.2.0 &>/dev/null \
    || echo "numactl module not available"

if [[ "${PARTITION}" != "arm" ]]; then
    echo "Loading module: STREAM/5.10-GCC-13.3.0"
    module load --ignore_cache STREAM/5.10-GCC-13.3.0 &>/dev/null \
        || echo "STREAM module not available"
fi

echo "Loading module: OpenBLAS/0.3.27-GCC-13.3.0"
module load --ignore_cache OpenBLAS/0.3.27-GCC-13.3.0 &>/dev/null \
    || echo "OpenBLAS module not available"

echo "Loading module: OpenMPI/5.0.3-GCC-13.3.0"
module load --ignore_cache OpenMPI/5.0.3-GCC-13.3.0 &>/dev/null \
    || echo "OpenMPI module not available"

echo
echo "== lscpu =="
lscpu || echo "lscpu not available"

echo
echo "== /proc/cpuinfo (first 27 lines) =="
head -n 27 /proc/cpuinfo || echo "Cannot read /proc/cpuinfo"

echo
echo "== numactl --hardware =="
if command -v numactl &>/dev/null; then
    numactl --hardware || echo "numactl --hardware failed"
else
    echo "numactl not available"
fi

echo
echo "== /proc/meminfo =="
cat /proc/meminfo || echo "Cannot read /proc/meminfo"

# dmidecode requires root privileges
echo
echo "== dmidecode --type memory =="
if command -v dmidecode &>/dev/null; then
    dmidecode --type memory || echo "dmidecode failed (likely insufficient privileges)"
else
    echo "dmidecode not available"
fi

echo
echo "== GPU info (if present) =="
if command -v nvidia-smi &>/dev/null; then
    nvidia-smi -q | head -n 60 || echo "nvidia-smi failed"
else
    echo "No nvidia-smi found (probably CPU-only node)"
fi

echo
echo "== STREAM-like bandwidth benchmark =="
if [[ "${PARTITION}" != "arm" ]]; then
    # Options: stream_1Kx10M, stream_1Kx100M, stream_1Kx1B, stream_1Kx2.5B, stream_1Kx5B
    for stream_cmd in stream_1Kx10M stream_1Kx100M; do
        echo
        if command -v $stream_cmd &>/dev/null; then
            echo "Running: $stream_cmd (this may take a while)..."
            export OMP_NUM_THREADS=$(nproc)
            echo "OMP_NUM_THREADS set to $OMP_NUM_THREADS"
            $stream_cmd || echo "$stream_cmd failed"
        else
            echo "$stream_cmd not found in PATH; STREAM module may not have loaded correctly."
        fi
    done
else
    if make stream; then
        # Same options as above if Makefile is adapted
        for stream_cmd in ./bin/stream_1Kx10M ./bin/stream_1Kx100M; do
            echo
            export OMP_NUM_THREADS=$(nproc)
            echo "OMP_NUM_THREADS set to $OMP_NUM_THREADS"

            echo "Running: $stream_cmd (this may take a while)..."
            $stream_cmd || echo "$stream_cmd failed"
        done
    else
        echo "Make failed; skipping STREAM-like bandwidth benchmark."
    fi
fi

# echo
# echo "== Pointer-chasing latency benchmark =="
# if [[ -x ./latency_bench ]]; then
#     ./latency_bench || echo "latency_bench failed"
# else
#     echo "latency_bench not found or not executable"
# fi

echo
echo "== FLOPS mini-benchmark =="
if make flops; then
    echo "Running FLOPS mini-benchmark..."
    ./bin/flops_bench
else
    echo "Make failed; skipping FLOPS mini-benchmark."
fi

echo
echo "== HPL benchmark =="
# if PARTITION is not set or gpu skip HPL
if [[ -z "${PARTITION:-}" ]]; then
    echo "Skipping HPL benchmark for unknown partition."
elif [[ "${PARTITION}" == "gpu" ]]; then
    echo "Skipping HPL benchmark for GPU partition."
else
    pushd hpl-2.3 &>/dev/null || { echo "hpl-2.3 directory not found"; exit 1; }
    if [[ -f bin/"${PARTITION}"/xhpl ]]; then
        # Compiling can take a while so lauch a shell in each partition and
        # build there once instead of:
        # make arch="${PARTITION}" &>/dev/null

        export HPL_DAT_FILE="HPL-${PARTITION}.dat"

        echo "Copying hpl-files/${HPL_DAT_FILE} to hpl-2.3/bin/${PARTITION}/HPL.dat"
        cp "../hpl-files/${HPL_DAT_FILE}" "bin/${PARTITION}/HPL.dat" || { echo "Failed to copy HPL .dat file"; exit 1; }

        pushd "bin/${PARTITION}" &>/dev/null || { echo "hpl-2.3/bin/${PARTITION} directory not found"; exit 1; }

        # Get the number of tasks based on partition running: {"arm": 48, "x86": 128}
        HPL_N_TASKS=$(nproc)
        echo "HPL_N_TASKS set to ${HPL_N_TASKS}"

        echo "Running HPL benchmark (this may take a while)..."
        mpirun -np "${HPL_N_TASKS}" ./xhpl || echo "HPL benchmark failed"

        popd &>/dev/null
    else
        echo "HPL executable for partition '${PARTITION}' not found; skipping HPL benchmark."
    fi
    popd &>/dev/null
fi

echo
echo "Hardware validation finished."
