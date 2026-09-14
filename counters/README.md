# Hardware/Performance Counters

- [Dumps by Partition](#dumps-by-partition)
  - [x86](#dumps-by-partition-x86)
  - [ARM](#dumps-by-partition-arm)
  - [GPU](#dumps-by-partition-gpu)
    - [Modules used for dumps](#modules-used-for-dumps)
- [Independent Counters (available on all partitions)](#independent-counters-available-on-all-partitions)
  - [Core execution & control](#core-execution-control)
  - [Memory hierarchy (generic view)](#memory-hierarchy-generic-view)
  - [Derived / portable metrics](#derived-portable-metrics)
- [Partition Exclusive Counters](#partition-exclusive-counters)
  - [x86](#partition-exclusive-counters-x86)
  - [ARM](#partition-exclusive-counters-arm)
  - [GPU](#partition-exclusive-counters-gpu)
    - [Core execution & occupancy](#core-execution-occupancy)
    - [Memory hierarchy](#memory-hierarchy)
    - [Control & efficiency](#control-efficiency)
- [Summary Table](#summary-table)
- [Selected Counters](#selected-counters)
  - [Selection Criteria](#selection-criteria)
  - [Common Counters (All Partitions)](#common-counters-all-partitions)
    - [Execution and Control](#execution-and-control)
    - [Memory Behavior](#memory-behavior)
    - [Derived Metrics (Computed)](#derived-metrics-computed)
  - [Partition-Specific Counters](#partition-specific-counters)
    - [x86](#partition-specific-counters-x86)
    - [ARM](#partition-specific-counters-arm)
    - [GPU](#partition-specific-counters-gpu)
  - [Summary](#summary)
 
## Dumps by Partition

### <a name="dumps-by-partition-x86"></a> x86

- [`perf list --details`](dumps/x86/perf_list.txt)
- [`papi_avail`](dumps/x86/papi_avail.txt)
- [`papi_native_avail`](dumps/x86/papi_native_avail.txt)

### <a name="dumps-by-partition-arm"></a> ARM

- [`perf list --details`](dumps/arm/perf_list.txt)
- [`papi_avail`](dumps/arm/papi_avail.txt)
- [`papi_native_avail`](dumps/arm/papi_native_avail.txt)

### <a name="dumps-by-partition-gpu"></a> GPU

- [`perf list --details`](dumps/gpu/perf_list.txt)
- [`papi_avail`](dumps/gpu/papi_avail.txt) (Same as x86)
- [`papi_native_avail`](dumps/gpu/papi_native_avail.txt) (Same as x86)
- [`ncu --query-metrics`](dumps/gpu/ncu_metrics.txt)
- [`ncu --list-sections`](dumps/gpu/ncu_sections.txt)

#### Modules used for dumps

- **PAPI/7.1.0-GCCcore-13.3.0**: Performance Application Programming Interface
    (PAPI) library;
- **CUDA/12.9.1**: NVIDIA CUDA Toolkit (includes `ncu` command).

## Independent Counters (available on all partitions)

These counters are exposed consistently across **x86, ARM, and GPU platforms**,
either through `perf`, `PAPI`, or vendor tooling. They represent architectural
or architectural-equivalent events usable for cross-platform performance
comparison.

### Core execution & control

- `instructions` — retired instructions
- `cycles` — total CPU or SM cycles
- `branch-instructions`
- `branch-misses`
- `stalled-cycles-frontend` / `idle-cycles-frontend`
- `stalled-cycles-backend` / `idle-cycles-backend`

### Memory hierarchy (generic view)

- `cache-references`
- `cache-misses`
- L1 data cache accesses / misses
- L2 cache accesses / misses
- Last-level cache (LLC) accesses / misses *(architecture dependent)*

### Derived / portable metrics

- IPC (instructions per cycle)
- Cache miss rates (L1, L2, LLC)
- Backend vs frontend stall ratios

These counters are accessible through:

- `perf list` (CPU)
- `PAPI_TOT_INS`, `PAPI_TOT_CYC`, `PAPI_L1_DCM`, etc.
- GPU equivalents via Nsight Compute (mapped to SM and memory pipeline metrics)

---

## Partition Exclusive Counters

### <a name="partition-exclusive-counters-x86"></a> x86

These counters are available only on x86 processors and exposed via `perf` and
PAPI native events.

**Microarchitecture-specific counters**

- `cpu_clk_unhalted.*`
- `uops_retired.*`
- `int_misc.*`
- `fp_arith_inst_retired.*`
- `resource_stalls.*`

**Cache & memory hierarchy**

- `l1d.replacement`
- `l2_lines_in`, `l2_lines_out`
- `llc_misses`, `llc_references`
- `mem_load_retired.*`
- `mem_store_retired.*`

**Uncore / memory controller**

- `uncore_imc_reads`
- `uncore_imc_writes`
- `uncore_cas_count_read`
- `uncore_cas_count_write`

These allow accurate **memory bandwidth**, **latency**, and **instruction mix**
analysis on EPYC systems.

### <a name="partition-exclusive-counters-arm"></a> ARM

ARM-specific counters appear in `perf list` and `papi_native_avail`, reflecting
SVE and ARM PMU semantics.

**SVE & vector execution**

* `sve_inst_spec`
* `sve_predicated_inst_spec`
* `sve_vector_length_active`
* `fp_spec`, `fp_retired`

**Pipeline & execution**

* `stall_frontend`
* `stall_backend`
* `inst_retired`
* `br_mis_pred`

**Memory subsystem**

* `l1d_cache_refill`
* `l1d_cache_access`
* `l2d_cache_refill`
* `bus_access`
* `memory_error`

These counters are unique to ARM and enable analysis of:

* Vector utilization efficiency
* Memory-bound vs compute-bound behavior
* SVE scalability effects

### <a name="partition-exclusive-counters-gpu"></a> GPU

GPU counters come from **Nsight Compute** (`ncu`) and are not exposed via `perf`.

#### Core execution & occupancy

- `sm__cycles_active.avg`
- `sm__inst_executed.sum`
- `sm__warps_active.avg`
- `sm__warps_launched.sum`
- `smsp__inst_executed_pipe_fp32`
- `smsp__inst_executed_pipe_fp64`
- `smsp__inst_executed_pipe_tensor`

#### Memory hierarchy

- `dram__bytes_read.sum`
- `dram__bytes_write.sum`
- `lts__t_bytes.sum` (L2 traffic)
- `l1tex__t_bytes.sum`
- `dram__throughput.avg.pct_of_peak_sustained_elapsed`

#### Control & efficiency

- `sm__warps_stalled_*`
- `smsp__issue_active.avg`
- `sm__throughput.avg.pct_of_peak_sustained_elapsed`

These counters enable:

- GPU roofline modeling (FLOPs vs memory traffic)
- Identification of memory-bound vs compute-bound kernels
- SM occupancy and utilization analysis

## Summary Table

Category              | x86 | ARM     | GPU
--------------------- | --- | ------- | -------------
Instructions / Cycles | ✓   | ✓       | ✓
Cache hierarchy       | ✓   | ✓       | ✓
Vector / SIMD         | AVX | SVE     | Tensor / SIMT
Memory bandwidth      | ✓   | ✓       | ✓
Uncore / fabric       | ✓   | limited | ✗
GPU SM / warp metrics | ✗   | ✗       | ✓

## Selected Counters

### Selection Criteria

Counters were selected according to the following principles:

1. **Relevance to Jacobi computation**
    - Emphasis on memory accesses, cache behavior, and sustained throughput.
2. **Cross-platform comparability**
    - Preference for counters that exist (or have clear equivalents) on x86, ARM,
        and GPU.
3. **Minimal yet sufficient set**
    - Enough information to support roofline modeling and bottleneck classification
        without over-instrumentation.
4. **Availability**
    - Only counters confirmed to be exposed by the collected dumps were selected.

### Common Counters (All Partitions)

These counters form the **baseline performance model** used across CPU and
GPU platforms.

#### Execution and Control

- `instructions`
- `cycles`
- `branch-misses`
- `stalled-cycles-backend` / `idle-cycles-backend`

**Purpose:** Quantifies overall execution efficiency, instruction throughput,
and backend pressure typical of memory-bound workloads.

#### Memory Behavior

- `cache-references`
- `cache-misses`
- L1 data cache accesses and misses
- Last-level cache (LLC or equivalent) accesses/misses

**Purpose:** Measures data movement intensity and cache efficiency, which
dominate Jacobi performance.

#### Derived Metrics (Computed)

- Instructions per cycle (IPC)
- Cache miss rates (L1, L2, LLC)
- Estimated memory bandwidth usage
- Operational intensity (FLOPs / byte)

These derived metrics enable direct comparison with Roofline performance ceilings.

### Partition-Specific Counters

#### <a name=partition-specific-counters-x86></a> x86

The x86 platform exposes detailed microarchitectural and uncore events that
enable fine-grained memory analysis.

**Selected counters:**

- `mem_load_retired.*`
- `mem_store_retired.*`
- `l2_lines_in`, `l2_lines_out`
- `llc_references`, `llc_misses`
- `uncore_imc_reads`, `uncore_imc_writes`
- `fp_arith_inst_retired.*`

**Rationale:** These counters allow direct estimation of memory bandwidth,
cache pressure, and floating-point activity, which are critical for diagnosing
Jacobi stencil performance.

#### <a name=partition-specific-counters-arm></a> ARM

ARM counters emphasize vector execution and memory hierarchy behavior.

**Selected counters:**

- `sve_inst_spec`
- `fp_spec`
- `l1d_cache_refill`
- `l2d_cache_refill`
- `bus_access`
- `stall_backend`

**Rationale:** SVE-related counters characterize vector utilization, while cache
refill events quantify memory traffic generated by stencil accesses.

#### <a name=partition-specific-counters-gpu></a> GPU

GPU performance data is obtained via Nsight Compute metrics.

**Selected counters:**

**Compute and execution**
- `sm__inst_executed.sum`
- `smsp__inst_executed_pipe_fp32`
- `smsp__inst_executed_pipe_fp64`
- `sm__cycles_active.avg`

**Memory system**
- `dram__bytes_read.sum`
- `dram__bytes_write.sum`
- `l2_tex__t_bytes.sum`
- `dram__throughput.avg.pct_of_peak_sustained_elapsed`

**Occupancy and efficiency**
- `sm__warps_active.avg`
- `sm__warps_stalled_*`

**Rationale:** These metrics enable accurate characterization of memory throughput,
SM utilization, and compute-to-memory balance, which are essential for interpreting
Jacobi performance on GPUs.

### Summary

The selected counters collectively enable:

- Quantification of memory-bound behavior across architectures
- Construction of architecture-specific roofline models
- Identification of performance bottlenecks (memory vs compute)
- Fair comparison between x86, ARM, and GPU executions

This counter set provides sufficient observability while remaining minimal and
reproducible across heterogeneous platforms.
