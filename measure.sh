#!/bin/sh
# Execute N runs of Jacobi benchmark and process measurements.
# Export the following environment variables before running this script:
#   N            - number of runs
#   PROG         - program name (e.g., "jacobi")
#   ARGS         - program arguments (e.g., "1024 1024 1024 10")
#   THREADS      - number of threads to use
#   ADD_CXXFLAGS - additional C++ compiler flags (partition-specific)
#   OUTPUT_DIR   - directory to store output files

# Create output directory
mkdir -p "${OUTPUT_DIR}"

# Force recompilation
rm -f "bin/${PROG}" 2>/dev/null || true
make "bin/${PROG}" "ADD_CXXFLAGS=${ADD_CXXFLAGS}"

# Run Jacobi N times
for i in $(seq 1 "${N}"); do
    echo "=== Run #${i} ==="
    make run PROG="${PROG}" ARGS="${ARGS}" THREADS="${THREADS}" \
        | tee "${OUTPUT_DIR}/jacobi_run_${i}.out"
    echo
done

echo "All ${N} runs completed. Outputs: ${OUTPUT_DIR}"

# Measurements results processing script
echo "Starting measurements script..."; echo

./measure.py --input_dir "${OUTPUT_DIR}" \
    | tee "${OUTPUT_DIR}/summary.out"

if [ -z "${EVENTS}" ]; then
    echo
    echo "No EVENTS set, skipping perf stat measurement."
    exit 0
else
    # Run jacobi with perf stat for single run
    echo
    echo "Running jacobi with perf stat..."
    echo "EVENTS=${EVENTS}"

    perf stat -e "${EVENTS}" -o "${OUTPUT_DIR}/jacobi_perf_stat.out" -- \
        make run PROG="${PROG}" ARGS="${ARGS}" THREADS="${THREADS}" \
        | tee "${OUTPUT_DIR}/jacobi_perf_run.out"

    echo "Perf stat measurement completed. Output: ${OUTPUT_DIR}/jacobi_perf_stat.out"
fi

if [ -z "${METRICS}" ]; then
    echo
    echo "No METRICS set, skipping ncu measurement."
    exit 0
else
    # Run jacobi with ncu for single run
    echo
    echo "Running jacobi with ncu..."
    echo "METRICS=${METRICS}"

    ncu --metrics "${METRICS}" -o "${OUTPUT_DIR}/jacobi_ncu_report" -- \
        make run PROG="${PROG}" ARGS="${ARGS}" THREADS="${THREADS}" \
        | tee "${OUTPUT_DIR}/jacobi_ncu_run.out"

    echo "ncu measurement completed. Output: ${OUTPUT_DIR}/jacobi_ncu_report.ncu-rep"
fi
