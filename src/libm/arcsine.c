/* SPDX-License-Identifier: CC0-1.0 */
/* The arcsine of a float (asinf). */
#include "libm/math_error.h"
#include "libm/absolute_value.h"
#include "libm/arcsine.h"
#include "libm/arcsine_kernel.h"
#include "libm/error_mode.h"
#include "libm/is_not_a_number.h"

/* In radians, -pi/2 to pi/2. A domain error outside -1 to 1. */
f32 Arcsine(f32 x)
{
    MathError error;
    f32 value = ArcsineKernel(x);

    if (g_mathErrorMode == MATH_ERROR_MODE_OFF || IsNotANumber(x)) {
        return value;
    }
    if (AbsoluteValue(x) > 1.0f) {
        error.kind = MATH_ERROR_DOMAIN;
        error.function = "asinf";
        error.errorCode = 0;
        error.firstArg = error.secondArg = x;
        error.result = 0.0;
        ReportMathError(&error, MATH_ERRNO_DOMAIN);
        return FinishMathError(&error);
    }
    return value;
}
