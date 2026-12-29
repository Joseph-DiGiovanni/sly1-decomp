/* SPDX-License-Identifier: CC0-1.0 */
/* The remainder of x / y for floats (fmodf). */
#include "libm/math_error.h"
#include "libm/error_mode.h"
#include "libm/float_remainder.h"
#include "libm/float_remainder_kernel.h"
#include "libm/is_not_a_number.h"

/* The remainder has the sign of x. A domain error when y is zero. */
f32 FloatRemainder(f32 x, f32 y)
{
    MathError error;
    f32 value = FloatRemainderKernel(x, y);

    if (g_mathErrorMode == MATH_ERROR_MODE_OFF || IsNotANumber(y) || IsNotANumber(x)) {
        return value;
    }
    if (y == 0.0f) {
        error.kind = MATH_ERROR_DOMAIN;
        error.function = "fmodf";
        error.errorCode = 0;
        error.firstArg = x;
        error.secondArg = y;
        if (g_mathErrorMode == MATH_ERROR_MODE_FINITE) {
            error.result = x;
        } else {
            error.result = 0.0 / 0.0;
        }
        ReportMathError(&error, MATH_ERRNO_DOMAIN);
        return FinishMathError(&error);
    }
    return value;
}
