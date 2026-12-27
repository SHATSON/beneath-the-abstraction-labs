/* vec.c */
double dot(const double *a, const double *b, int n);
double norm2(const double *a, int n) { return dot(a, a, n); }

/* dot.c */
double dot(const double *a, const double *b, int n)
{ double s = 0; for (int i = 0; i < n; i++) s += a[i] * b[i]; return s; }

/* unused.c - never called by anyone */
#include <stdio.h>
void banner(void) { puts("this function is never linked in"); }

/* scale.c - lives in a second library and needs norm2 from the first */
double norm2(const double *a, int n);
double rms(const double *a, int n) { return norm2(a, n) / n; }

/* main.c */
#include <stdio.h>
double rms(const double *a, int n);
int main(void) { double v[] = {3, 4}; printf("rms = %g\n", rms(v, 2)); return 0; }
