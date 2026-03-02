# Advanced Computing Architectures <br/> Work Assignment 2

## Repository Structure

### Jacobi Implementation Related

- [src/](src/): Source codes for Jacobi implementations:
    - [jacobi-original.cpp](src/jacobi-original.cpp): Original implementation;
    - [jacobi-openmp.cpp](src/jacobi-openmp.cpp): OpenMP parallelized implementation;
    - [jacobi-arm.cpp](src/jacobi-arm.cpp): ARM-specific optimizations;
    - [jacobi-x86.cpp](src/jacobi-x86.cpp): x86-specific optimizations;
    - [jacobi-tmp.cpp](src/jacobi-tmp.cpp): CPU-independent optimizations for ARM and x86;
    - [jacobi-gpu.cu](src/jacobi-gpu.cu): CUDA GPU implementation;
    - [jacobi-sycl.cpp](src/jacobi-sycl.cpp): SYCL GPU implementation;
    - [jacobi.cpp](src/jacobi.cpp): Final optimized implementation.
- [tests/](tests/):
    - [test_jacobi.cpp](tests/test_jacobi.cpp): Jacobi high-confidence regression test for various grid sizes.
- [bin/](bin/): Compiled implementations and tests binaries.
- [Makefile](Makefile): Compilation instructions for Jacobi implementations and tests,
    additionally providing execution and testing targets.
- [jobs/](jobs/):
    - SLURM job scripts for single Jacobi execution:
        - [single_run_jacobi_arm.sh](jobs/single_run_jacobi_arm.sh)
        - [single_run_jacobi_x86.sh](jobs/single_run_jacobi_x86.sh)
        - [single_run_jacobi_gpu.sh](jobs/single_run_jacobi_gpu.sh)
    - SLURM job scripts for Jacobi measurements:
        - [measure_jacobi_arm.sh](jobs/measure_jacobi_arm.sh)
        - [measure_jacobi_x86.sh](jobs/measure_jacobi_x86.sh)
        - [measure_jacobi_gpu.sh](jobs/measure_jacobi_gpu.sh)
- [measure.sh](measure.sh): Script to execute Jacobi implementations multiple times and collect execution time statistics.
- [measure.py](measure.py): Python script to parse and analyze execution time statistics collected by `measure.sh`.
- [out/](out/): Output files with the best Jacobi optimization measurements for each partition, parameter set and thread count.
- [.github/workflows/jacobi.yml](.github/workflows/jacobi.yml): GitHub Actions workflow
    for building, executing and testing Jacobi implementations on push and pull request events.

### Miscellaneous

- [validate_hw/](validate_hw/): Hardware validation scripts and instructions (Task 1.1):
    - [src/](validate_hw/src/): Source codes for STREAM benchmarks and custom FLOPS mini-benchmark;
    - [out/](validate_hw/out/): Output files from hardware validation runs per partition;
    - SLURM job scripts for hardware validation:
        - [validate_hw_arm.sh](validate_hw/validate_hw_arm.sh)
        - [validate_hw_x86.sh](validate_hw/validate_hw_x86.sh)
        - [validate_hw_gpu.sh](validate_hw/validate_hw_gpu.sh)
    - [validate_hw.sh](validate_hw/validate_hw.sh): Main script to run hardware validations (partition-agnostic);
    - [README.md](validate_hw/README.md): Instructions on compiling and running HPL and STREAM benchmarks.
- [roofline-plotter/](roofline-plotter/): Tool to generate roofline plots.
- [intel-advisor/](intel-advisor/): Intel Advisor roofline analysis on x86 partition.
- [counters/](counters/): Performance counter collection and analysis (Task 2.1):
    - [dumps/](dumps/): Contains performance counter dump files;
    - [README.md](counters/README.md): Extensive list of performance counters for
        each partition, and counters selection process.

### Documentation

- [assignment.pdf](assignment.pdf): Work assignment description.
- [report/](report/): LaTeX report files by task.
- [submissions/](submissions/): PDF deliverables grouped by task:
    - [task1](submissions/task1/pg60238_pg61153_pg61527.pdf)
    - [task2](submissions/task2/pg60238_pg61153_pg61527.pdf)
