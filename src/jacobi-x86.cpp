/*
 * Optimized for AMD EPYC 7742 (Zen 2):
 *   - 64 cores/socket (dual-socket = 128 cores)
 *   - 256 MB shared L3 cache (8 CCDs)
 *   - AVX2 256-bit SIMD
 */

#include <iostream>
#include <vector>
#include <string>
#include <cstdlib>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <algorithm> // for std::swap
#include <omp.h>

// Cache blocking parameters tuned for AMD EPYC 7742
// L2 cache: 512 KiB per core, L3: 256 MB shared
// Block sizes chosen to fit working set in L2 cache
constexpr size_t BLOCK_I = 32;  // Blocking factor for i dimension
constexpr size_t BLOCK_J = 32;  // Blocking factor for j dimension

/**
 * @brief Runs the memory-bound 7-point stencil for num_steps.
 *        Optimized with OpenMP parallelization, SIMD vectorization,
 *        and cache blocking for AMD EPYC 7742.
 */
void run_base_stencil(
    std::vector<double>& grid_a,
    std::vector<double>& grid_b,
    size_t nx, size_t ny, size_t nz,
    size_t num_steps)
{
    // Pointers for swapping grids
    double* read_grid_ptr  = grid_a.data();
    double* write_grid_ptr = grid_b.data();

    // Diffusion constant
    const double C = 0.1;

    // Precompute strides for better performance
    const size_t stride_i = ny * nz;
    const size_t stride_j = nz;

    // Time-stepping loop
    for (size_t t = 0; t < num_steps; ++t) {

        // define w and r as restricted pointers for better optimization
        double* __restrict__ r = read_grid_ptr;
        double* __restrict__ w = write_grid_ptr;

        // Cache-blocked stencil computation with OpenMP parallelization
        // Using collapse(2) to parallelize over blocked i and j dimensions
        // This provides better load balancing across 128 cores
        #pragma omp parallel for collapse(2) schedule(static)
        for (size_t ii = 1; ii < nx - 1; ii += BLOCK_I) {
            for (size_t jj = 1; jj < ny - 1; jj += BLOCK_J) {

                // Compute block boundaries
                const size_t i_end = std::min(ii + BLOCK_I, nx - 1);
                const size_t j_end = std::min(jj + BLOCK_J, ny - 1);

                // Process block
                for (size_t i = ii; i < i_end; ++i) {
                    for (size_t j = jj; j < j_end; ++j) {

                        // Base index for this (i,j) row
                        const size_t base_idx = i * stride_i + j * stride_j;

                        // SIMD-vectorized innermost loop over k dimension
                        // The k dimension is contiguous in memory, ideal for vectorization
                        #pragma omp simd
                        for (size_t k = 1; k < nz - 1; ++k) {
                            const size_t idx = base_idx + k;

                            // Load self point
                            const double self = r[idx];

                            // Load 6 neighbors
                            const double neighbor_sum = r[idx + stride_j] +  // (i, j+1, k)
                                                        r[idx - stride_j] +  // (i, j-1, k)
                                                        r[idx + stride_i] +  // (i+1, j, k)
                                                        r[idx - stride_i] +  // (i-1, j, k)
                                                        r[idx + 1] +         // (i, j, k+1)
                                                        r[idx - 1];          // (i, j, k-1)

                            // Compute stencil: 8 FLOPs per point
                            w[idx] = self + C * (neighbor_sum - 6.0 * self);
                        }
                    }
                }
            }
        }

        // Swap grids for the next iteration
        #pragma omp single
        {
            std::swap(read_grid_ptr, write_grid_ptr);
        }
    }
}

/**
 * @brief Initializes the 3D grid with NUMA-aware first-touch policy.
 *        Parallelized to ensure data is placed on the NUMA node that will access it.
 */
void initialize_grid(std::vector<double>& grid, size_t nx, size_t ny, size_t nz) {
    const size_t stride_i = ny * nz;
    const size_t stride_j = nz;

    // Parallel initialization with first-touch policy for NUMA awareness
    // This ensures memory pages are allocated on the NUMA node of the thread that first touches them
    #pragma omp parallel for collapse(2) schedule(static)
    for (size_t i = 0; i < nx; ++i) {
        for (size_t j = 0; j < ny; ++j) {
            for (size_t k = 0; k < nz; ++k) {
                const size_t current_idx = i * stride_i + j * stride_j + k;
                if (i == 0 || i == nx - 1 || j == 0 || j == ny - 1 || k == 0 || k == nz - 1) {
                    grid[current_idx] = 1.0; // Boundary
                } else {
                    grid[current_idx] = 0.0; // Interior
                }
            }
        }
    }
    // Add a hot-spot in the middle
    grid[(nx / 2 * stride_i) + (ny / 2 * stride_j) + (nz / 2)] = 100.0;
}


int main(int argc, char* argv[]) {
    if (argc!= 5) {
        std::cerr << "Usage: " << argv << " <nx> <ny> <nz> <num_steps>" << std::endl;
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

    // Get number of OpenMP threads
    int num_threads = 1;
    #pragma omp parallel
    {
        #pragma omp single
        num_threads = omp_get_num_threads();
    }

    std::cout << "--- 3D Jacobi Stencil (Memory-Bound) ---" << std::endl;
    std::cout << "Optimized for AMD EPYC 7742 (Zen 2)" << std::endl;
    std::cout << "Grid Dimensions: " << nx << " x " << ny << " x " << nz << " (" << total_size << " points)" << std::endl;
    std::cout << "Time Steps:      " << num_steps << std::endl;
    std::cout << "Memory:          " << (total_size * sizeof(double) * 2 / 1024.0 / 1024.0) << " MB" << std::endl;
    std::cout << "OpenMP Threads:  " << num_threads << std::endl;
    std::cout << "Block Size:      " << BLOCK_I << " x " << BLOCK_J << std::endl;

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
    std::cout << "------------------------------------------" << std::endl;
    std::cout << "Elapsed Time:  " << elapsed.count() << " seconds" << std::endl;
    std::cout << "Total FLOPs:   " << (total_flops / 1e9) << " GFLOPs" << std::endl;
    std::cout << "Performance:   " << gflops_per_sec << " GFLOPS/s" << std::endl;
    std::cout << "Est. Bandwidth: " << gbytes_per_sec << " GB/s" << std::endl;
    std::cout << "------------------------------------------" << std::endl;
    return 0;
}
