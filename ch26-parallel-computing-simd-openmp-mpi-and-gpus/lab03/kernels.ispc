// kernels.ispc - SPMD kernels: each "program instance" handles one element; ISPC maps a gang of
// instances onto the lanes of one SIMD register.

export uniform float dot(uniform const float a[], uniform const float b[], uniform int n)
{
	float s = 0;				// varying: one partial sum per program instance (lane)
	foreach (i = 0 ... n)			// the gang walks through i in steps of the gang size
		s += a[i] * b[i];
	return reduce_add(s);			// combine the lanes into one uniform value
}

// Escape-time iterations for c = x + iy, written as if for one point.
static inline int mandel(float cx, float cy, uniform int maxit)
{
	float x = 0, y = 0;
	int it = 0;
	while (it < maxit && x * x + y * y <= 4.0f) {	// lanes leave this loop at different times
		float nx = x * x - y * y + cx;
		y = 2.0f * x * y + cy;
		x = nx;
		++it;
	}
	return it;
}

export void mandelbrot(uniform float x0, uniform float y0, uniform float dx, uniform float dy,
		       uniform int w, uniform int h, uniform int maxit, uniform int out[])
{
	foreach (j = 0 ... h, i = 0 ... w)
		out[j * w + i] = mandel(x0 + i * dx, y0 + j * dy, maxit);
}
