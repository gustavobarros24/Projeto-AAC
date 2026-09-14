#include <iostream>
#include <vector>
#include <string>
#include <cstdlib>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <algorithm>

// Optimizations:
// 1. Remove function kernel_compute_point and inline its logic directly into the innermost loop of run_base_stencil.
// 2. Inlined the stencil math directly inside the k loop (vectorization).
// 3. Precomputed `yz = ny * nz` and a `(i, j)` base to reduce repeated multiplications in the hot loop.
// 4. Added 2D cache blocking over (i,j) using BLOCK_I/BLOCK_J.
// 5. Add __restrict__ qualifiers (vectorization hints) to pointers. (grid data)
// 6. Added software prefetch (k-direction + next j-plane) to help hide memory latency.

// Block sizes for cache blocking
// ARM A64FX         : L2 cache 8 MiB per CMG    -> 16x16 blocks
// x86 AMD EPYC 7742 : L2 cache 512 KiB per core -> 32x32 blocks
#ifndef BLOCK_I
#define BLOCK_I 16
#endif

#ifndef BLOCK_J
#define BLOCK_J BLOCK_I
#endif

// SIMD width
// ARM A64FX         : SVE512       = 8 doubles
// x86 AMD EPYC 7742 : AVX2 256-bit = 4 doubles
#ifndef SIMD_LEN
#define SIMD_LEN 4
#endif

// Prefetch distance in the k direction (in elements, not bytes).
// Typical starting points: 16..64 (depends on CPU + memory latency).
#ifndef PREFETCH_K
#define PREFETCH_K 32
#endif

// Prefetch the next j-row "plane" for the same i (helps when ny is large).
// 1 = enable, 0 = disable
#ifndef PREFETCH_NEXT_J
#define PREFETCH_NEXT_J 0
#endif

static inline void prefetch_ro(const double* p) {
    __builtin_prefetch(p, 0, 3); // read, high temporal locality
}

void run_base_stencil(
    std::vector<double>& grid_a,
    std::vector<double>& grid_b,
    size_t nx, size_t ny, size_t nz,
    size_t num_steps)
{
    double* read_grid_ptr  = grid_a.data();
    double* write_grid_ptr = grid_b.data();

    const double C = 0.1;
    const size_t yz = ny * nz;

    #pragma omp parallel
    {
        for (size_t t = 0; t < num_steps; ++t) {

            // Restrict-qualified aliases for this timestep
            const double* __restrict__ r = read_grid_ptr;
            double*       __restrict__ w = write_grid_ptr;

            #pragma omp for collapse(2) schedule(static)
            for (size_t ii = 1; ii < nx - 1; ii += BLOCK_I) {
                for (size_t jj = 1; jj < ny - 1; jj += BLOCK_J) {

                    const size_t i_end = std::min(ii + BLOCK_I, nx - 1);
                    const size_t j_end = std::min(jj + BLOCK_J, ny - 1);

                    for (size_t i = ii; i < i_end; ++i) {
                        for (size_t j = jj; j < j_end; ++j) {

                            const size_t base = i * yz + j * nz;

                            // Prefetch the next j-row plane for this i (optional)
                            #if PREFETCH_NEXT_J
                            if (j + 1 < ny - 1) {
                                // Grab a couple of streams that will be used soon:
                                // self line and +/-yz (east/west) for the next j.
                                const size_t base_nextj = base + nz;
                                prefetch_ro(r + base_nextj + 1);
                                prefetch_ro(r + base_nextj + yz + 1);
                                prefetch_ro(r + base_nextj - yz + 1);
                            }
                            #endif

                            // Explicit vectorization control
                            #pragma omp simd simdlen(SIMD_LEN)
                            for (size_t k = 1; k < nz - 1; ++k) {

                                // Software prefetching in k-direction
                                #if PREFETCH_K > 0
                                    const size_t kpf = k + PREFETCH_K;
                                    if (kpf < nz - 1) {
                                        const size_t idxpf = base + kpf;
                                        // Prefetch the streams used by the stencil
                                        prefetch_ro(r + idxpf);        // self
                                        prefetch_ro(r + idxpf + 1);    // up
                                        prefetch_ro(r + idxpf - 1);    // down
                                        prefetch_ro(r + idxpf + nz);   // north
                                        prefetch_ro(r + idxpf - nz);   // south
                                        prefetch_ro(r + idxpf + yz);   // east
                                        prefetch_ro(r + idxpf - yz);   // west
                                    }
                                #endif

                                const size_t idx = base + k;

                                const double self = r[idx];

                                const double neighbor_sum =
                                    r[idx + nz] +     // north
                                    r[idx - nz] +     // south
                                    r[idx + yz] +     // east
                                    r[idx - yz] +     // west
                                    r[idx + 1] +      // up
                                    r[idx - 1];       // down

                                w[idx] = self + C * (neighbor_sum - 6.0 * self);
                            }
                        }
                    }
                }
            }

            #pragma omp single
            {
                std::swap(read_grid_ptr, write_grid_ptr);
            }
        }
    }
}

void initialize_grid(std::vector<double>& grid, size_t nx, size_t ny, size_t nz) {
    // const size_t total_size = nx * ny * nz;
    #pragma omp parallel for collapse(2) schedule(static)
    for (size_t i = 0; i < nx; ++i) {
        for (size_t j = 0; j < ny; ++j) {
            for (size_t k = 0; k < nz; ++k) {
                size_t current_idx = (i * ny * nz) + (j * nz) + k;
                if (i == 0 || i == nx - 1 || j == 0 || j == ny - 1 || k == 0 || k == nz - 1) {
                    grid[current_idx] = 1.0; // Boundary
                } else {
                    grid[current_idx] = 0.0; // Interior
                }
            }
        }
    }
    // Add a hot-spot in the middle
    grid[(nx / 2 * ny * nz) + (ny / 2 * nz) + (nz / 2)] = 100.0;
}


int main(int argc, char* argv[]) {
    if (argc!= 5) {
        std::cerr << "Usage: " << argv[0] << " <nx> <ny> <nz> <num_steps>" << std::endl;
        return 1;
    }

    // Parse command-line arguments
    size_t nx = 0, ny = 0, nz = 0, num_steps = 0;
    try {
        nx = std::stoull(argv[1]);
        ny = std::stoull(argv[2]);
        nz = std::stoull(argv[3]);
        num_steps = std::stoull(argv[4]);
    } catch (const std::exception& e) {
        std::cerr << "Error: Invalid arguments. " << e.what() << std::endl;
        return 1;
    }

    if (nx < 3 || ny < 3 || nz < 3 || num_steps < 1) {
         std::cerr << "Error: Dimensions must be >= 3 and steps >= 1." << std::endl;
         return 1;
    }

    size_t total_size = nx * ny * nz;
    size_t inner_size = (nx - 2) * (ny - 2) * (nz - 2);

    std::cout << "--- 3D Jacobi Stencil (Memory-Bound) ---" << std::endl;
    std::cout << "Grid Dimensions: " << nx << " x " << ny << " x " << nz << " (" << total_size << " points)" << std::endl;
    std::cout << "Time Steps:      " << num_steps << std::endl;
    std::cout << "Memory:          " << (total_size * sizeof(double) * 2 / 1024.0 / 1024.0) << " MB" << std::endl;

    // Allocate and initialize grids
    std::vector<double> grid_a(total_size);
    std::vector<double> grid_b(total_size);
    initialize_grid(grid_a, nx, ny, nz);

    // Start timer
    auto start_time = std::chrono::high_resolution_clock::now();

    // Run the stencil
    run_base_stencil(grid_a, grid_b, nx, ny, nz, num_steps);

    // Stop timer
    auto end_time = std::chrono::high_resolution_clock::now();
    std::chrono::duration<double> elapsed = end_time - start_time;

    // Calculate performance
    // 8 FLOPs per point per time step
    double flops_per_step = static_cast<double>(inner_size) * 8.0;
    double total_flops = flops_per_step * static_cast<double>(num_steps);
    double gflops_per_sec = (total_flops / elapsed.count()) / 1e9;

    // Calculate bandwidth
    // 7 reads + 1 write = 8 accesses * 8 bytes/double = 64 bytes
    double bytes_per_step = static_cast<double>(inner_size) * 64.0;
    double total_bytes = bytes_per_step * static_cast<double>(num_steps);
    double gbytes_per_sec = (total_bytes / elapsed.count()) / 1e9;

    std::cout << std::fixed << std::setprecision(4);
    std::cout << "----------------------------------------" << std::endl;
    std::cout << "Elapsed Time:   " << elapsed.count() << " seconds" << std::endl;
    std::cout << "Total FLOPs:    " << (total_flops / 1e9) << " GFLOPs" << std::endl;
    std::cout << "Performance:    " << gflops_per_sec << " GFLOPS/s" << std::endl;
    std::cout << "Est. Bandwidth: " << gbytes_per_sec << " GB/s" << std::endl;
    std::cout << "----------------------------------------" << std::endl;
    return 0;
}
