/* SPDX-License-Identifier: CC0-1.0 */
/* The tangent of a float (tanf). */
#include "common.h"
#include "libm/float_bits.h"
#include "libm/reduce_by_half_pi.h"
#include "libm/tangent.h"
#include "libm/tangent_kernel.h"

#define TANGENT_UNREDUCED_LIMIT_BITS 0x3F490FDA     /* just under pi/4 */

/* The angle is in radians; NaN for an infinite one. */
f32 Tangent(f32 x)
{
    f32 parts[2];
    s32 magnitude;
    s32 quadrant;

    FLOAT_TO_BITS(magnitude, x);
    magnitude &= FLOAT_ABS_MASK;
    if (magnitude <= TANGENT_UNREDUCED_LIMIT_BITS) {
        return TangentKernel(x, 0.0f, 1);
    }
    if (magnitude > FLOAT_MAX_BITS) {
        return x - x;
    }
    quadrant = ReduceByHalfPi(x, parts);
    return TangentKernel(parts[0], parts[1], 1 - 2 * (quadrant & 1));
}
