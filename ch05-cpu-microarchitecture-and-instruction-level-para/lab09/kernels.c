/* kernels.c - the summation loops from Lab 3, marked for llvm-mca.
 * The markers are assembler comments: they change nothing in the generated code. */
#define N 4096
double a[N];

double sum1(void)
{
    double s0 = 0;
    for (int i = 0; i < N; i++) {
        __asm__ volatile("# LLVM-MCA-BEGIN sum1");
        s0 += a[i];
        __asm__ volatile("# LLVM-MCA-END");
    }
    return s0;
}

double sum4(void)
{
    double s0 = 0, s1 = 0, s2 = 0, s3 = 0;
    for (int i = 0; i < N; i += 4) {
        __asm__ volatile("# LLVM-MCA-BEGIN sum4");
        s0 += a[i]; s1 += a[i + 1]; s2 += a[i + 2]; s3 += a[i + 3];
        __asm__ volatile("# LLVM-MCA-END");
    }
    return (s0 + s1) + (s2 + s3);
}
