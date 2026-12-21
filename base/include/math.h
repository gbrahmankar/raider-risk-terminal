#ifndef BASE_MATH_H
#define BASE_MATH_H

#include "core.h"

////////////////////////////////
//~ gab : range types

//- gab : 1-range

union Rng1u64
{
    struct
    {
        u64 min;
        u64 max;
    };
    u64 v[2];
};

#define r1u64(min, max) rng_1u64((min), (max))
Rng1u64 rng_1u64(u64 min, u64 max);
Rng1u64 shift_1u64(Rng1u64 r, u64 x);
Rng1u64 pad_1u64(Rng1u64 r, u64 x);
u64 center_1u64(Rng1u64 r);
bool contains_1u64(Rng1u64 r, u64 x);
u64 dim_1u64(Rng1u64 r);
Rng1u64 union_1u64(Rng1u64 a, Rng1u64 b);
Rng1u64 intersect_1u64(Rng1u64 a, Rng1u64 b);
u64 clamp_1u64(Rng1u64 r, u64 v);

#endif //BASE_MATH_H