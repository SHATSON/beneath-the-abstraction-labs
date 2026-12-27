/* vec.h - a type-generic growable array using macros. VEC(int) is a struct holding an
 * int pointer, a length and a capacity; vec_push grows it by doubling. */
#ifndef VEC_H
#define VEC_H
#include <stdint.h>
#include <stdlib.h>

#define VEC(T) struct { T *data; size_t len, cap; }

/* Evaluates to 0 on success, -1 if memory ran out (the vector is left unchanged). */
#define vec_push(v, x)                                                              \
    ((v)->len == (v)->cap && vec_grow_((void **)&(v)->data, &(v)->cap,              \
                                       sizeof *(v)->data) != 0                      \
        ? -1 : ((v)->data[(v)->len++] = (x), 0))

#define vec_free(v) (free((v)->data), (v)->data = NULL, (v)->len = (v)->cap = 0)

static inline int vec_grow_(void **data, size_t *cap, size_t elem)
{
    size_t ncap = *cap ? *cap * 2 : 8;
    if (ncap > SIZE_MAX / elem) return -1;                  /* size would overflow */
    void *p = realloc(*data, ncap * elem);
    if (!p) return -1;
    *data = p;
    *cap = ncap;
    return 0;
}
#endif
