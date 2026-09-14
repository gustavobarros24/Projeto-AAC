/*
 * High-confidence regression test for the 3D 7-point Jacobi stencil.
 *
 * Goal:
 *   Ensure that future optimizations (OpenMP, vectorization, blocking, etc.)
 *   do not change the numerical behavior of the existing implementation in
 *   jacobi.cpp.
 *
 * Strategy:
 *   - We build a small test grid using the same initialize_grid() routine
 *     as the main program.
 *   - We run one time step with the optimized implementation
 *     run_base_stencil().
 *   - In this test file, we independently compute the expected result for
 *     the same time step, using a scalar reference loop that calls the
 *     same kernel_compute_point() function as the main code.
 *
 *   Because the reference loop and the optimized implementation share the
 *   same kernel, any change in the way the stencil is applied (loop bounds,
 *   indexing, swapping logic, etc.) will show up as a mismatch.
 */

#include <cassert>
#include <iostream>
#include <vector>
#include <cmath>
#include <tuple>
#include <new>      // std::bad_alloc
#include <cstddef>  // size_t

// Rename main to avoid conflicts when including jacobi.cpp
#define main jacobi_main
#include "../src/jacobi.cpp"
#undef main

inline void reference_compute_point(
    double* read_grid_ptr,
    double* write_grid_ptr,
    size_t i, size_t j, size_t k,
    size_t ny, size_t nz,
    double C)
{
    size_t current_idx = (i * ny * nz) + (j * nz) + k;

    double self = read_grid_ptr[current_idx];

    double n_north = read_grid_ptr[current_idx + nz];       // (i, j+1, k)
    double n_south = read_grid_ptr[current_idx - nz];       // (i, j-1, k)
    double n_east  = read_grid_ptr[current_idx + (ny*nz)];  // (i+1, j, k)
    double n_west  = read_grid_ptr[current_idx - (ny*nz)];  // (i-1, j, k)
    double n_up    = read_grid_ptr[current_idx + 1];        // (i, j, k+1)
    double n_down  = read_grid_ptr[current_idx - 1];        // (i, j, k-1)

    double neighbor_sum = n_north + n_south + n_east + n_west + n_up + n_down;
    write_grid_ptr[current_idx] = self + C * (neighbor_sum - 6.0 * self);
}

// Scalar reference application of ONE Jacobi step.
void reference_step(
    const std::vector<double>& in,
    std::vector<double>& out,
    size_t nx, size_t ny, size_t nz)
{
    double* read_grid_ptr  = const_cast<double*>(in.data());
    double* write_grid_ptr = out.data();

    const double C = 0.1;

    for (size_t i = 1; i < nx - 1; ++i) {
        for (size_t j = 1; j < ny - 1; ++j) {
            for (size_t k = 1; k < nz - 1; ++k) {
                reference_compute_point(read_grid_ptr, write_grid_ptr,
                                        i, j, k, ny, nz, C);
            }
        }
    }
}

static void run_case(size_t nx, size_t ny, size_t nz)
{
    const size_t total_size = nx * ny * nz;
    const size_t steps = 1;
    const double tol = 1e-12;

    std::cout << "Running regression case: "
              << nx << "x" << ny << "x" << nz
              << "\t(" << total_size << " elements)\n";

    // Allocate per-case so memory is released between cases
    std::vector<double> A, B, R_in, R_out;

    try {
        A.resize(total_size);
        B.resize(total_size);
        R_in.resize(total_size);
        R_out.resize(total_size);
    } catch (const std::bad_alloc&) {
        std::cerr << "ERROR: Allocation failed for grid "
                  << nx << "x" << ny << "x" << nz
                  << " (try running on a compute node with more RAM).\n";
        std::exit(1);
    }

    initialize_grid(A, nx, ny, nz);
    initialize_grid(R_in, nx, ny, nz);

    run_base_stencil(A, B, nx, ny, nz, steps);
    reference_step(R_in, R_out, nx, ny, nz);

    for (size_t i = 0; i < total_size; ++i) {
        double diff = std::fabs(B[i] - R_out[i]);
        if (diff >= tol) {
            std::cerr << "Mismatch at index " << i
                      << " for grid " << nx << "x" << ny << "x" << nz
                      << ": B=" << B[i]
                      << ", R_out=" << R_out[i]
                      << ", diff=" << diff << "\n";
        }
        assert(diff < tol);
    }

    std::cout << "\033[0;32m✓ Passed\033[0m\n\n";
}

int main()
{
    // Sizes used in the report tables (Task 2.4)
    // ARM: 12^3, 68^3, 256^3, 512^3
    // x86: 10^3, 26^3, 104^3, 256^3, 512^3
    const std::vector<std::tuple<size_t,size_t,size_t>> cases = {
        {10, 10, 10},
        {12, 12, 12},
        {26, 26, 26},
        {68, 68, 68},
        {104, 104, 104},
        {256, 256, 256},
        {512, 512, 512}
    };

    for (const auto& c : cases)
        run_case(std::get<0>(c), std::get<1>(c), std::get<2>(c));

    std::cout << "\033[0;32m✓ All Jacobi regression cases passed.\033[0m\n";
    return 0;
}
