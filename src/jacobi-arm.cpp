/*
 * jacobi.cpp
 *
 * This program implements a 3D 7-point Jacobi stencil, a classic example of
 * a memory-bandwidth-bound algorithm. It uses a naive "streaming"
 * implementation where each time step reads the entire grid from
 * main memory and writes the new grid back.
 *
 * Build (Fujitsu A64FX / ARM SVE512):
 *   g++ -o solve_mem -O3 -std=c++17 -fopenmp -march=armv8.2-a+sve -msve-vector-bits=512 jacobi.cpp
 *   Or with FCC: FCC -O3 -Kfast,openmp,sve jacobi.cpp -o solve_mem
 * Might need the flag -D_ISOC23_SOURCE=0 depending on version
 * Run:
 * ./solve_mem <nx> <ny> <nz> <num_steps>
 * Example:
 * ./solve_mem 256 256 256 10
 */

#include <iostream>
#include <vector>
#include <string>
#include <cstdlib>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <stdexcept>
#include <algorithm> // for std::swap
#include <omp.h>

// Tile sizes optimized for A64FX L2 cache (8 MiB per CMG, shared by ~12 cores)
// Each tile should fit in L2 while allowing data reuse
constexpr size_t TILE_I = 16;  // Tile size for i dimension
constexpr size_t TILE_J = 16;  // Tile size for j dimension


//
// --- KERNEL CONFIGURATION ---
//
// The 7-point stencil kernel optimized for SVE512 vectorization.
// Uses restrict pointers to enable better aliasing analysis.
// The innermost loop (k) is vectorized with SIMD.
//
inline void kernel_compute_row(
    const double* __restrict__ read_grid_ptr,
    double* __restrict__ write_grid_ptr,
    size_t i, size_t j,
    size_t ny, size_t nz,
    double C,
    size_t k_start, size_t k_end)
{
    const size_t base_idx = (i * ny * nz) + (j * nz);
    const size_t stride_i = ny * nz;
    
    // Vectorized innermost loop with SIMD pragma
    // SVE512 can process 8 doubles per vector instruction
    #pragma omp simd aligned(read_grid_ptr, write_grid_ptr: 64) simdlen(8)
    for (size_t k = k_start; k < k_end; ++k) {
        const size_t current_idx = base_idx + k;
        
        // The "self" point
        const double self = read_grid_ptr[current_idx];

        // The 6 neighbors - using precomputed offsets
        const double n_north = read_grid_ptr[current_idx + nz];       // (i, j+1, k)
        const double n_south = read_grid_ptr[current_idx - nz];       // (i, j-1, k)
        const double n_east  = read_grid_ptr[current_idx + stride_i]; // (i+1, j, k)
        const double n_west  = read_grid_ptr[current_idx - stride_i]; // (i-1, j, k)
        const double n_up    = read_grid_ptr[current_idx + 1];        // (i, j, k+1)
        const double n_down  = read_grid_ptr[current_idx - 1];        // (i, j, k-1)

        // --- KERNEL ---
        // 8 FLOPs per point
        // 7 reads, 1 write
        // AI = 8 FLOPs / (8 reads/writes * 8 bytes/double) = 0.125 FLOPs/Byte
        // This is extremely low, hence MEMORY-BOUND.
        
        const double neighbor_sum = n_north + n_south + n_east + n_west + n_up + n_down;
        
        write_grid_ptr[current_idx] = self + C * (neighbor_sum - 6.0 * self);
    }
}

/**
 * @brief Runs the memory-bound 7-point stencil for num_steps.
 * Optimized for Fujitsu A64FX with:
 * - Loop tiling for L2 cache efficiency (8 MiB CMG-shared)
 * - Collapsed parallel loops for better load balancing across 48 cores
 * - SIMD vectorization targeting SVE512 (8 doubles/vector)
 * - Static scheduling for predictable memory access patterns
 */
void run_base_stencil(
    std::vector<double>& grid_a,
    std::vector<double>& grid_b,
    size_t nx, size_t ny, size_t nz,
    size_t num_steps) 
{
    // Pointers for swapping grids
    double* read_grid_ptr = grid_a.data();
    double* write_grid_ptr = grid_b.data();

    // Diffusion constant
    const double C = 0.1;
    
    // Compute number of tiles
    const size_t num_tiles_i = ((nx - 2) + TILE_I - 1) / TILE_I;
    const size_t num_tiles_j = ((ny - 2) + TILE_J - 1) / TILE_J;

    // Time-stepping loop
    for (size_t t = 0; t < num_steps; ++t) {
        
        // Tiled parallel loop with collapse for better load balancing
        // on A64FX's 48 cores organized in 4 CMGs
        #pragma omp parallel for collapse(2) schedule(static)
        for (size_t ti = 0; ti < num_tiles_i; ++ti) {
            for (size_t tj = 0; tj < num_tiles_j; ++tj) {
                
                // Compute tile boundaries
                const size_t i_start = 1 + ti * TILE_I;
                const size_t i_end = std::min(i_start + TILE_I, nx - 1);
                const size_t j_start = 1 + tj * TILE_J;
                const size_t j_end = std::min(j_start + TILE_J, ny - 1);
                
                // Process tile with innermost loop vectorized
                for (size_t i = i_start; i < i_end; ++i) {
                    for (size_t j = j_start; j < j_end; ++j) {
                        // Call vectorized kernel for the entire row
                        kernel_compute_row(read_grid_ptr, write_grid_ptr,
                                          i, j, ny, nz, C, 1, nz - 1);
                    }
                }
            }
        }
        
        // Swap grids for the next iteration
        std::swap(read_grid_ptr, write_grid_ptr);
    }
}

/**
 * @brief Initializes the 3D grid with first-touch policy for NUMA optimization.
 * On A64FX, each CMG has its own HBM2 memory controller, so first-touch
 * ensures data is placed in the memory closest to the thread that will use it.
 */
void initialize_grid(std::vector<double>& grid, size_t nx, size_t ny, size_t nz) {
    const size_t num_tiles_i = ((nx - 2) + TILE_I - 1) / TILE_I;
    const size_t num_tiles_j = ((ny - 2) + TILE_J - 1) / TILE_J;
    
    // Parallel initialization with same tiling pattern as computation
    // This ensures first-touch memory placement matches computation pattern
    #pragma omp parallel for collapse(2) schedule(static)
    for (size_t ti = 0; ti < num_tiles_i; ++ti) {
        for (size_t tj = 0; tj < num_tiles_j; ++tj) {
            const size_t i_start = 1 + ti * TILE_I;
            const size_t i_end = std::min(i_start + TILE_I, nx - 1);
            const size_t j_start = 1 + tj * TILE_J;
            const size_t j_end = std::min(j_start + TILE_J, ny - 1);
            
            for (size_t i = i_start; i < i_end; ++i) {
                for (size_t j = j_start; j < j_end; ++j) {
                    #pragma omp simd
                    for (size_t k = 1; k < nz - 1; ++k) {
                        size_t current_idx = (i * ny * nz) + (j * nz) + k;
                        grid[current_idx] = 0.0; // Interior
                    }
                }
            }
        }
    }
    
    // Initialize boundaries (sequential is fine, boundaries are small)
    // Set z-boundaries (k = 0 and k = nz-1)
    #pragma omp parallel for collapse(2) schedule(static)
    for (size_t i = 0; i < nx; ++i) {
        for (size_t j = 0; j < ny; ++j) {
            grid[(i * ny * nz) + (j * nz) + 0] = 1.0;        // k = 0
            grid[(i * ny * nz) + (j * nz) + (nz - 1)] = 1.0; // k = nz-1
        }
    }
    
    // Set y-boundaries (j = 0 and j = ny-1)
    #pragma omp parallel for schedule(static)
    for (size_t i = 0; i < nx; ++i) {
        for (size_t k = 0; k < nz; ++k) {
            grid[(i * ny * nz) + (0 * nz) + k] = 1.0;        // j = 0
            grid[(i * ny * nz) + ((ny - 1) * nz) + k] = 1.0; // j = ny-1
        }
    }
    
    // Set x-boundaries (i = 0 and i = nx-1)
    #pragma omp parallel for collapse(2) schedule(static)
    for (size_t j = 0; j < ny; ++j) {
        for (size_t k = 0; k < nz; ++k) {
            grid[(0 * ny * nz) + (j * nz) + k] = 1.0;        // i = 0
            grid[((nx - 1) * ny * nz) + (j * nz) + k] = 1.0; // i = nx-1
        }
    }
    
    // Add a hot-spot in the middle
    grid[(nx / 2 * ny * nz) + (ny / 2 * nz) + (nz / 2)] = 100.0;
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

    // Get OpenMP thread info
    int num_threads = 1;
    #pragma omp parallel
    {
        #pragma omp single
        num_threads = omp_get_num_threads();
    }

    std::cout << "--- 3D Jacobi Stencil (Memory-Bound) ---" << std::endl;
    std::cout << "Grid Dimensions: " << nx << " x " << ny << " x " << nz << " (" << total_size << " points)" << std::endl;
    std::cout << "Time Steps:      " << num_steps << std::endl;
    std::cout << "Memory:          " << (total_size * sizeof(double) * 2 / 1024.0 / 1024.0) << " MB" << std::endl;
    std::cout << "OpenMP Threads:  " << num_threads << std::endl;
    std::cout << "Tile Size:       " << TILE_I << " x " << TILE_J << std::endl;

    // Allocate and initialize grids
    std::vector<double> grid_a(total_size);
    std::vector<double> grid_b(total_size);
    
    // Initialize both grids in parallel for proper NUMA first-touch
    initialize_grid(grid_a, nx, ny, nz);
    initialize_grid(grid_b, nx, ny, nz);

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
