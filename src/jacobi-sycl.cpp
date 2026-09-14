/*
 * MCA/MEI - ACA - Work Assignment 2
 * Task 2.7: Port implementation to SYCL utilising both CPUs and GPUs simultaneously.
 *
 * Compile example (on Deucalion/Intel DevCloud with oneAPI):
 * icpx -fsycl -O3 sycl-jacobi.cpp -o sycl-jacobi -fsycl-targets=nvptx64-nvidia-cuda,spir64
 *
 *
 * Usage:
 * ./sycl-jacobi <nx> <ny> <nz> <steps> <gpu_ratio>
 * Example: ./sycl-jacobi 512 512 512 10 0.8
 * (0.8 means 80% of the workload goes to GPU, 20% to CPU)
 */

#include <iostream>
#include <vector>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <sycl/sycl.hpp>

using namespace sycl;

// --- KERNEL LOGIC ---
// Adapted to be called from inside a SYCL kernel.
// Note: We pass flat pointers and dimensions.
inline void kernel_compute_point(
    double* read_grid,
    double* write_grid,
    size_t i, size_t j, size_t k,
    size_t ny, size_t nz,
    double C)
{
    size_t current_idx = (i * ny * nz) + (j * nz) + k;

    double self = read_grid[current_idx];

    // Neighbors
    double n_north = read_grid[current_idx + nz];       // (i, j+1, k)
    double n_south = read_grid[current_idx - nz];       // (i, j-1, k)
    double n_east  = read_grid[current_idx + (ny*nz)];  // (i+1, j, k)
    double n_west  = read_grid[current_idx - (ny*nz)];  // (i-1, j, k)
    double n_up    = read_grid[current_idx + 1];        // (i, j, k+1)
    double n_down  = read_grid[current_idx - 1];        // (i, j, k-1)

    double neighbor_sum = n_north + n_south + n_east + n_west + n_up + n_down;
    write_grid[current_idx] = self + C * (neighbor_sum - 6.0 * self);
}

int main(int argc, char* argv[]) {
    if (argc != 6) {
        std::cerr << "Usage: " << argv[0] << " <nx> <ny> <nz> <steps> <gpu_ratio>" << std::endl;
        std::cerr << "gpu_ratio: 0.0 to 1.0 (e.g., 0.9 for 90% GPU)" << std::endl;
        return 1;
    }

    size_t nx = std::stoull(argv[1]);
    size_t ny = std::stoull(argv[2]);
    size_t nz = std::stoull(argv[3]);
    size_t num_steps = std::stoull(argv[4]);
    float gpu_ratio = std::stof(argv[5]);

    size_t total_size = nx * ny * nz;
    
    // 1. SETUP SYCL QUEUES
    // We try to create queues for both devices.
    queue q_gpu, q_cpu;
    try {
        q_gpu = queue(gpu_selector_v);
        q_cpu = queue(cpu_selector_v);
    } catch (exception const& e) {
        std::cerr << "Device selection failed: " << e.what() << std::endl;
        std::cerr << "Make sure you have both CPU and GPU SYCL runtimes available." << std::endl;
        return 1;
    }

    std::cout << "--- Hybrid CPU+GPU Jacobi ---" << std::endl;
    std::cout << "GPU: " << q_gpu.get_device().get_info<info::device::name>() << std::endl;
    std::cout << "CPU: " << q_cpu.get_device().get_info<info::device::name>() << std::endl;

    // 2. MEMORY ALLOCATION (USM)
    // We use malloc_shared so both CPU and GPU can access the data.
    // Ideally, we allocate in the context that does the most work (GPU).
    double* grid_a = malloc_shared<double>(total_size, q_gpu);
    double* grid_b = malloc_shared<double>(total_size, q_gpu);

    // Initialize (Parallelized on CPU for simplicity, or could use q_gpu)
    // Note: Boundary conditions logic remains same as original
    for (size_t i = 0; i < nx; ++i) {
        for (size_t j = 0; j < ny; ++j) {
            for (size_t k = 0; k < nz; ++k) {
                size_t idx = (i * ny * nz) + (j * nz) + k;
                if (i==0 || i==nx-1 || j==0 || j==ny-1 || k==0 || k==nz-1)
                    grid_a[idx] = 1.0;
                else
                    grid_a[idx] = 0.0;
            }
        }
    }
    // Hotspot
    grid_a[(nx/2 * ny * nz) + (ny/2 * nz) + (nz/2)] = 100.0;

    // 3. DOMAIN DECOMPOSITION
    // We split along the X axis (outermost dimension 'i').
    // Total internal rows to process: nx - 2 (indices 1 to nx-2)
    size_t total_work_rows = nx - 2;
    
    // Calculate split point
    size_t gpu_rows = static_cast<size_t>(total_work_rows * gpu_ratio);
    size_t cpu_rows = total_work_rows - gpu_rows;

    // Define ranges
    // GPU processes i from 1 to gpu_rows
    // CPU processes i from (1 + gpu_rows) to (total_work_rows)
    size_t split_index = 1 + gpu_rows; 

    std::cout << "Workload Split (X-dimension):" << std::endl;
    std::cout << "  GPU: Rows 1 to " << split_index - 1 << " (" << gpu_rows << " rows)" << std::endl;
    std::cout << "  CPU: Rows " << split_index << " to " << nx - 2 << " (" << cpu_rows << " rows)" << std::endl;

    auto start_time = std::chrono::high_resolution_clock::now();
    const double C = 0.1;

    // 4. MAIN LOOP
    for (size_t t = 0; t < num_steps; ++t) {
        
        std::vector<event> events;

        // --- SUBMIT GPU WORK ---
        if (gpu_rows > 0) {
            auto e_gpu = q_gpu.submit([&](handler& h) {
                // Range: 3D range. 
                // X dimension is 'gpu_rows'. Y and Z are full internal sizes.
                range<3> r_gpu(gpu_rows, ny - 2, nz - 2);

                h.parallel_for(r_gpu, [=](id<3> idx) {
                    // Mapping SYCL ID to Global Grid Coordinates
                    // idx[0] goes from 0 to gpu_rows-1.
                    // We need global i to start at 1.
                    size_t i = idx[0] + 1; 
                    size_t j = idx[1] + 1;
                    size_t k = idx[2] + 1;

                    kernel_compute_point(grid_a, grid_b, i, j, k, ny, nz, C);
                });
            });
            events.push_back(e_gpu);
        }

        // --- SUBMIT CPU WORK ---
        if (cpu_rows > 0) {
            auto e_cpu = q_cpu.submit([&](handler& h) {
                range<3> r_cpu(cpu_rows, ny - 2, nz - 2);

                h.parallel_for(r_cpu, [=](id<3> idx) {
                    // Mapping SYCL ID to Global Grid Coordinates
                    // idx[0] goes from 0 to cpu_rows-1.
                    // We need global i to start at split_index.
                    size_t i = idx[0] + split_index;
                    size_t j = idx[1] + 1;
                    size_t k = idx[2] + 1;

                    kernel_compute_point(grid_a, grid_b, i, j, k, ny, nz, C);
                });
            });
            events.push_back(e_cpu);
        }

        // --- BARRIER ---
        // We must wait for both to finish before swapping pointers.
        // This is where implicit data migration might happen (Coherency).
        for(auto& e : events) e.wait();

        // Swap pointers
        std::swap(grid_a, grid_b);
    }

    auto end_time = std::chrono::high_resolution_clock::now();
    std::chrono::duration<double> elapsed = end_time - start_time;

    // Performance metrics calculation
    size_t inner_size = (nx - 2) * (ny - 2) * (nz - 2);
    
    // 8 FLOPs per point per time step
    double flops_per_step = static_cast<double>(inner_size) * 8.0;
    double total_flops = flops_per_step * static_cast<double>(num_steps);
    double gflops_per_sec = (total_flops / elapsed.count()) / 1e9;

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

    // Cleanup
    free(grid_a, q_gpu);
    free(grid_b, q_gpu);

    return 0;
}