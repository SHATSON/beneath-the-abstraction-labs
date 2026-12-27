/* fixed.c - Q16.16 fixed-point arithmetic and its error against double.
 * Build: cc -std=c17 -Wall -Wextra -O2 -o fixed fixed.c -lm
 */
#include <inttypes.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>

typedef int32_t q16;                 /* 16 integer bits . 16 fraction bits */
#define Q_ONE  (1 << 16)
#define PI     3.14159265358979323846   /* M_PI is POSIX, not ISO C */

static q16    q_from(double d) { return (q16)lround(d * Q_ONE); }
static double q_to(q16 q)      { return (double)q / Q_ONE; }

/* Multiply in 64 bits, then shift back down, rounding to nearest.
 * Right-shifting a negative number is implementation-defined in C;
 * GCC and Clang use an arithmetic shift, which is what we want. */
static q16 q_mul(q16 a, q16 b)
{
    int64_t p = (int64_t)a * b;
    return (q16)((p + (1 << 15)) >> 16);
}

/* Scale the dividend up first. Multiply instead of shifting left,
 * because left-shifting a negative value is undefined behavior. */
static q16 q_div(q16 a, q16 b)
{
    return (q16)(((int64_t)a * Q_ONE) / b);
}

/* sin(x) for |x| <= pi.
 * Step 1: fold into [-pi/2, pi/2] using sin(x) = sin(pi - x).
 * Step 2: Taylor series to x^9, written so that every coefficient is a
 *   small integer divisor:
 *   x * (1 - x^2/6 * (1 - x^2/20 * (1 - x^2/42 * (1 - x^2/72))))
 * Writing the coefficients as Q16.16 constants instead fails badly:
 * 1/362880 is about 0.18 units of 2^-16, so it rounds to zero. */
static q16 q_sin(q16 x)
{
    const q16 half_pi = q_from(PI / 2), pi = q_from(PI);
    if (x > half_pi)  x = pi - x;
    if (x < -half_pi) x = -pi - x;

    q16 x2 = q_mul(x, x);
    q16 r = Q_ONE - x2 / 72;
    r = Q_ONE - q_mul(x2, r) / 42;
    r = Q_ONE - q_mul(x2, r) / 20;
    r = Q_ONE - q_mul(x2, r) / 6;
    return q_mul(x, r);
}

int main(void)
{
    printf("resolution: %.10f (2^-16)\n", 1.0 / Q_ONE);
    printf("range     : [%.5f, %.5f]\n", q_to(INT32_MIN), q_to(INT32_MAX));
    printf("3.25 * -1.5 = %.6f\n", q_to(q_mul(q_from(3.25), q_from(-1.5))));
    printf("10 / 3      = %.6f\n", q_to(q_div(q_from(10), q_from(3))));

    /* Maximum error of q_sin over [-pi, pi]. */
    double worst = 0, at = 0;
    for (int i = -10000; i <= 10000; i++) {
        double x = PI * i / 10000.0;
        double err = fabs(q_to(q_sin(q_from(x))) - sin(x));
        if (err > worst) { worst = err; at = x; }
    }
    printf("q_sin max abs error over [-pi, pi]: %.2e at x = %.4f\n", worst, at);

    /* Accumulated error: add 0.01 one hundred thousand times. */
    q16 qsum = 0; float fsum = 0; double dsum = 0;
    for (int i = 0; i < 100000; i++) { qsum += q_from(0.01); fsum += 0.01f; dsum += 0.01; }
    printf("sum of 100000 x 0.01: q16=%.6f float=%.6f double=%.10f (exact 1000)\n",
           q_to(qsum), fsum, dsum);
    return 0;
}
