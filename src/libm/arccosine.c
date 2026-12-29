/* SPDX-License-Identifier: CC0-1.0 */
/* The arccosine of a float (acosf). */
#include "libm/math_error.h"
#include "libm/absolute_value.h"
#include "libm/arccosine.h"
#include "libm/arccosine_kernel.h"
#include "libm/error_mode.h"
#include "libm/is_not_a_number.h"

/* In radians, 0 to pi. A domain error outside -1 to 1. */
f32 Arccosine(f32 x)
{
    MathError error;
    f32 value = ArccosineKernel(x);

    if (g_mathErrorMode == MATH_ERROR_MODE_OFF || IsNotANumber(x)) {
        return value;
    }
    if (AbsoluteValue(x) > 1.0f) {
        error.kind = MATH_ERROR_DOMAIN;
        error.function = "acosf";
        error.errorCode = 0;
        error.firstArg = error.secondArg = x;
        error.result = 0.0;
        ReportMathError(&error, MATH_ERRNO_DOMAIN);
        return FinishMathError(&error);
    }
    return value;
}
