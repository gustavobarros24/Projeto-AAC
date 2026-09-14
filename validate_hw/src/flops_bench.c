#include <stdio.h>
#include <stdlib.h>
#include <omp.h>

int main(int argc, char **argv) {
    long iters = (argc > 1) ? atol(argv[1]) : 50000000000L; // 5e10 default
    int threads;

    #pragma omp parallel
    {
        #pragma omp master
        threads = omp_get_num_threads();
    }

    double start = omp_get_wtime();
    double sum = 0.0;

    #pragma omp parallel for reduction(+:sum)
    for (long i = 0; i < iters; ++i) {
        double a = 1.000001, b = 1.000002, c = 1.000003, d = 1.000004;
        // 8 flops per iteration (4 mult, 4 add)
        sum += a * b;
        sum += c * d;
        sum += a * c;
        sum += b * d;
    }

    double elapsed = omp_get_wtime() - start;
    double flops_per_iter = 8.0;
    double total_flops = flops_per_iter * (double)iters;
    double gflops = total_flops / elapsed / 1.0e9;

    // prevent over-optimization
    if (sum == 0.0) {
        printf("Sum is zero (unlikely), ignore.\n");
    }

    printf("FLOPS benchmark:\n");
    printf("  iterations     : %ld\n", iters);
    printf("  threads        : %d\n", threads);
    printf("  time           : %.3f s\n", elapsed);
    printf("  approx GFLOP/s : %.2f\n", gflops);

    return 0;
}
