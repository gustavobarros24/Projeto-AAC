#include <cuda_runtime.h>
#include <iostream>
#include <vector>
#include <iomanip>
#include <algorithm>
#include <cstdlib>

//
// -------------------- Indexing --------------------
//
#define IDX(i,j,k,ny,nz) ((i)*(ny)*(nz) + (j)*(nz) + (k))

//
// --- KERNEL CONFIGURATION ---
//
__global__ void jacobi_kernel(const double* __restrict__ A, double* __restrict__ B, size_t nx, size_t ny, size_t nz) {
    size_t i = blockIdx.z * blockDim.z + threadIdx.z;
    size_t j = blockIdx.y * blockDim.y + threadIdx.y;
    size_t k = blockIdx.x * blockDim.x + threadIdx.x;

    if (i > 0 && i < nx - 1 && j > 0 && j < ny - 1 && k > 0 && k < nz - 1) {

        size_t idx = IDX(i,j,k,ny,nz);

        B[idx] =
            ( A[IDX(i-1,j,k,ny,nz)] +
              A[IDX(i+1,j,k,ny,nz)] +
              A[IDX(i,j-1,k,ny,nz)] +
              A[IDX(i,j+1,k,ny,nz)] +
              A[IDX(i,j,k-1,ny,nz)] +
              A[IDX(i,j,k+1,ny,nz)] ) * (1.0 / 6.0);
    }
}

//
// -------------------- Grid initialization --------------------
//
void initialize_grid(std::vector<double>& grid, size_t nx, size_t ny, size_t nz) {
    #pragma omp parallel for collapse(3) schedule(static)
    for (size_t i = 0; i < nx; ++i)
        for (size_t j = 0; j < ny; ++j)
            for (size_t k = 0; k < nz; ++k) {
                size_t idx = IDX(i,j,k,ny,nz);
                if (i == 0 || i == nx-1 || j == 0 || j == ny-1 || k == 0 || k == nz-1)
                    grid[idx] = 1.0;
                else
                    grid[idx] = 0.0;
            }

    grid[IDX(nx/2, ny/2, nz/2, ny, nz)] = 100.0;
}

//
// -------------------- GPU Jacobi implementation --------------------
//
void jacobi_gpu(double* h_A, size_t nx, size_t ny, size_t nz, size_t iters) {
    size_t total_size = nx * ny * nz;
    size_t bytes = total_size * sizeof(double);

    double *d_A = nullptr, *d_B = nullptr;
    cudaMalloc(&d_A, bytes);
    cudaMalloc(&d_B, bytes);

    cudaMemcpy(d_A, h_A, bytes, cudaMemcpyHostToDevice);

    dim3 block(8, 8, 8);
    dim3 grid((nz + block.x - 1) / block.x, (ny + block.y - 1) / block.y, (nx + block.z - 1) / block.z);

    for (size_t t = 0; t < iters; ++t) {
        jacobi_kernel<<<grid, block>>>(d_A, d_B, nx, ny, nz);
        std::swap(d_A, d_B);
    }

    cudaDeviceSynchronize();
    cudaMemcpy(h_A, d_A, bytes, cudaMemcpyDeviceToHost);

    cudaFree(d_A);
    cudaFree(d_B);
}

int main(int argc, char* argv[]) {
    if (argc != 5) {
        std::cerr << "Usage: " << argv[0]
                  << " <nx> <ny> <nz> <num_steps>\n";
        return 1;
    }

    size_t nx = std::stoull(argv[1]);
    size_t ny = std::stoull(argv[2]);
    size_t nz = std::stoull(argv[3]);
    size_t num_steps = std::stoull(argv[4]);

    if (nx < 3 || ny < 3 || nz < 3 || num_steps < 1) {
        std::cerr << "Error: Dimensions must be >=3 and steps >=1.\n";
        return 1;
    }

    size_t total_size = nx * ny * nz;
    size_t inner_size = (nx-2) * (ny-2) * (nz-2);

    std::cout << "--- 3D Jacobi GPU Stencil ---\n";
    std::cout << "Grid: " << nx << " x " << ny << " x " << nz
              << " (" << total_size << " points)\n";
    std::cout << "Time steps: " << num_steps << "\n";
    std::cout << "Memory: "
              << (total_size * 2 * sizeof(double) / 1024.0 / 1024.0)
              << " MB\n";

    std::vector<double> grid(total_size);
    initialize_grid(grid, nx, ny, nz);

    cudaEvent_t start, stop;
    cudaEventCreate(&start);
    cudaEventCreate(&stop);

    cudaEventRecord(start);
    jacobi_gpu(grid.data(), nx, ny, nz, num_steps);
    cudaEventRecord(stop);
    cudaEventSynchronize(stop);

    float milliseconds = 0.0f;
    cudaEventElapsedTime(&milliseconds, start, stop);

    double flops_per_step = static_cast<double>(inner_size) * 8.0;
    double total_flops = flops_per_step * num_steps;
    double gflops = total_flops / (milliseconds / 1000.0) / 1e9;

    double bytes_per_step = static_cast<double>(inner_size) * 64.0;
    double total_bytes = bytes_per_step * num_steps;
    double bandwidth = total_bytes / (milliseconds / 1000.0) / 1e9;

    std::cout << std::fixed << std::setprecision(4);
    std::cout << "------------------------------------------\n";
    std::cout << "Elapsed Time:   " << milliseconds / 1000.0 << " s\n";
    std::cout << "Total FLOPs:    " << (total_flops / 1e9) << " GFLOPs\n";
    std::cout << "Performance:    " << gflops << " GFLOPS/s\n";
    std::cout << "Est. Bandwidth: " << bandwidth << " GB/s\n";
    std::cout << "------------------------------------------\n";

    cudaEventDestroy(start);
    cudaEventDestroy(stop);

    return 0;
}

