#include "..\include\math.h"

Rng1u64 rng_1u64(u64 min, u64 max)                     { Rng1u64 r = {min, max}; if(r.min > r.max) { Swap(u64, r.min, r.max); } return r; }
Rng1u64 shift_1u64(Rng1u64 r, u64 x)                   { r.min += x; r.max += x; return r; }
Rng1u64 pad_1u64(Rng1u64 r, u64 x)                     { r.min -= x; r.max += x; return r; }
u64 center_1u64(Rng1u64 r)                             { u64 c = (r.min+r.max)/2; return c; }
bool contains_1u64(Rng1u64 r, u64 x)                    { bool c = (r.min <= x && x < r.max); return c; }
u64 dim_1u64(Rng1u64 r)                                { u64 c = ((r.max > r.min) ? (r.max - r.min) : 0); return c; }
Rng1u64 union_1u64(Rng1u64 a, Rng1u64 b)               { Rng1u64 c = {Min(a.min, b.min), Max(a.max, b.max)}; return c; }
Rng1u64 intersect_1u64(Rng1u64 a, Rng1u64 b)           { Rng1u64 c = {Max(a.min, b.min), Min(a.max, b.max)}; return c; }
u64 clamp_1u64(Rng1u64 r, u64 v)                       { v = Clamp(r.min, v, r.max); return v; }