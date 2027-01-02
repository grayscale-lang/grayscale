/*
 * math.h — Public interface for the math stdlib module.
 * Thin inline wrappers around <math.h> for trigonometry, rounding,
 * powers, and logarithms. Constants (PI, E, etc.) are emitted
 * directly by codegen.
 *
 * Author:  Marshall A Burns (@SchoolyB)
 * Copyright (c) 2025-Present Marshall A Burns
 * Licensed under the MIT License. See LICENSE for details.
 */

#ifndef GRAY_MATH_H
#define GRAY_MATH_H

#include <float.h>
#include "../runtime/runtime.h"
#include "../runtime/bigint.h"

/* This header's basename collides with the system <math.h>, and its inline
 * wrappers below need libc's declarations. In a grayc-generated program this
 * directory is on -isystem and shadows libc, so a plain `#include <math.h>`
 * loops back here — step past this directory with include_next. In the
 * libgrayrt.a build the directory is not on the search path, so a plain
 * include resolves straight to libc. __has_include_next / include_next are
 * GNU/Clang, already required by this project; the __has_include_next guard
 * keeps the mechanism uniform with the other colliding stdlib headers,
 * whose system namesakes are absent on some platforms. */
#ifdef GRAY_GENERATED_C
#  if defined(__TINYC__) || (defined(__GNUC__) && defined(__APPLE__))
/* include_next re-finds this header when a quoted include from its own .c
 * file reached it (TinyCC, and GCC or Clang on macOS when the runtime is built from source);
 * <arpa/..> steps past this directory instead (<sys/..> on Windows,
 * which has no arpa/; Debian keeps no /usr/include/sys). */
#    if defined(_WIN32)
#      if __has_include(<sys/../math.h>)
#        include <sys/../math.h>
#      endif
#    else
#      include <arpa/../math.h>
#    endif
#  elif defined(__has_include_next)
#    if __has_include_next(<math.h>)
#      include_next <math.h>
#    endif
#  endif
#else
#  include <math.h>
#endif

/*@man abs
 *@module math
 *@group Arithmetic
 *@sig abs(n T) -> T
 *@desc Returns the absolute value of n. Works on every sized integer type (i8 to i256, u8 to u256) and on f32 and f64. Returns the same type as the input.
 *@example
 *   import @math
 *   println(math.abs(-5))
 *   println(math.abs(-3.14))
 *@end
 */
static inline int64_t  gray_math_abs_i64(int64_t value) { return value < 0 ? -value : value; }
static inline uint64_t gray_math_abs_u64(uint64_t value) { return value; }
static inline double   gray_math_abs_f64(double value) { return fabs(value); }

/*@man neg
 *@module math
 *@group Arithmetic
 *@sig neg(n T) -> T
 *@desc Returns the negation of n. Works on every signed integer type (i8 to i256) and on f32 and f64; unsigned types are rejected. Returns the same type as the input.
 *@example
 *   import @math
 *   println(math.neg(5))
 *   println(math.neg(-3.14))
 *@end
 */
/* neg is handled entirely by codegen — no C function needed */

/*@man sign
 *@module math
 *@group Arithmetic
 *@sig sign(n T) -> i64
 *@desc Returns -1 if n is negative, 0 if zero, or 1 if positive.
 *@example
 *   import @math
 *   println(math.sign(-7))
 *   println(math.sign(0))
 *   println(math.sign(3))
 *@end
 */
static inline int64_t gray_math_sign_i64(int64_t value) { return (value > 0) - (value < 0); }
static inline int64_t gray_math_sign_u64(uint64_t value) { return value != 0; }
static inline int64_t gray_math_sign_f64(double value) { return (value > 0) - (value < 0); }
static inline int64_t gray_math_sign_i128(gray_i128 value) {
    return gray_i128_gt(value, GRAY_I128_ZERO) - gray_i128_lt(value, GRAY_I128_ZERO);
}
static inline int64_t gray_math_sign_i256(gray_i256 value) {
    return gray_i256_gt(value, GRAY_I256_ZERO) - gray_i256_lt(value, GRAY_I256_ZERO);
}
static inline int64_t gray_math_sign_u128(gray_u128 value) { return !gray_u128_eq(value, GRAY_U128_ZERO); }
static inline int64_t gray_math_sign_u256(gray_u256 value) { return !gray_u256_eq(value, GRAY_U256_ZERO); }

/* Select before conversion. The controlling expression is never evaluated. */
#define gray_math_sign(value) _Generic((value), \
    float: gray_math_sign_f64, double: gray_math_sign_f64, \
    unsigned long: gray_math_sign_u64, unsigned long long: gray_math_sign_u64, \
    gray_i128: gray_math_sign_i128, gray_u128: gray_math_sign_u128, \
    gray_i256: gray_math_sign_i256, gray_u256: gray_math_sign_u256, \
    default: gray_math_sign_i64)(value)

/*@man min
 *@module math
 *@group Min/Max/Clamp
 *@sig min(a T, b T) -> T
 *@desc Returns the smaller of two values. Works on every integer and floating-point type; the arguments share one type, which is the result type.
 *@example
 *   import @math
 *   println(math.min(3, 7))
 *   println(math.min(1.5, 2.5))
 *@end
 */
static inline int64_t  gray_math_min_i64(int64_t left, int64_t right) { return left < right ? left : right; }
static inline uint64_t gray_math_min_u64(uint64_t left, uint64_t right) { return left < right ? left : right; }
static inline double   gray_math_min_f64(double left, double right) { return left < right ? left : right; }

/*@man max
 *@module math
 *@group Min/Max/Clamp
 *@sig max(a T, b T) -> T
 *@desc Returns the larger of two values. Works on every integer and floating-point type; the arguments share one type, which is the result type.
 *@example
 *   import @math
 *   println(math.max(3, 7))
 *   println(math.max(1.5, 2.5))
 *@end
 */
static inline int64_t  gray_math_max_i64(int64_t left, int64_t right) { return left > right ? left : right; }
static inline uint64_t gray_math_max_u64(uint64_t left, uint64_t right) { return left > right ? left : right; }
static inline double   gray_math_max_f64(double left, double right) { return left > right ? left : right; }

/*@man clamp
 *@module math
 *@group Min/Max/Clamp
 *@sig clamp(value T, min T, max T) -> T
 *@desc Clamps value to the range [min, max]. Works on every integer and floating-point type; the arguments share one type, which is the result type.
 *@example
 *   import @math
 *   println(math.clamp(15, 1, 10))
 *   println(math.clamp(1.5, 0.0, 1.0))
 *@end
 */
static inline int64_t gray_math_clamp_i64(int64_t value, int64_t low, int64_t high) {
    return value < low ? low : (value > high ? high : value);
}
static inline uint64_t gray_math_clamp_u64(uint64_t value, uint64_t low, uint64_t high) {
    return value < low ? low : (value > high ? high : value);
}
static inline double  gray_math_clamp_f64(double value, double low, double high) {
    return value < low ? low : (value > high ? high : value);
}

/*@man floor
 *@module math
 *@group Rounding
 *@sig floor(n f64) -> f64
 *@desc Rounds n down to the nearest integer value, returned as f64.
 *@example
 *   import @math
 *   println(math.floor(3.7))
 *   println(math.floor(-1.2))
 *@end
 */
static inline double gray_math_floor(double value) { return floor(value); }

/*@man ceil
 *@module math
 *@group Rounding
 *@sig ceil(n f64) -> f64
 *@desc Rounds n up to the nearest integer value, returned as f64.
 *@example
 *   import @math
 *   println(math.ceil(3.2))
 *   println(math.ceil(-1.8))
 *@end
 */
static inline double gray_math_ceil(double value) { return ceil(value); }

/*@man round
 *@module math
 *@group Rounding
 *@sig round(n f64) -> f64
 *@desc Rounds n to the nearest integer (half rounds away from zero), returned as f64.
 *@example
 *   import @math
 *   println(math.round(3.5))
 *   println(math.round(3.4))
 *@end
 */
static inline double gray_math_round(double value) { return round(value); }

/*@man trunc
 *@module math
 *@group Rounding
 *@sig trunc(n f64) -> f64
 *@desc Truncates n toward zero, returned as f64.
 *@example
 *   import @math
 *   println(math.trunc(3.9))
 *   println(math.trunc(-3.9))
 *@end
 */
static inline double gray_math_trunc(double value) { return trunc(value); }

/*@man pow
 *@module math
 *@group Powers/Roots
 *@sig pow(base f64, exp f64) -> f64
 *@desc Returns base raised to the power exp.
 *@example
 *   import @math
 *   println(math.pow(2.0, 10.0))
 *@end
 */
static inline double gray_math_pow(double base, double exponent) { return pow(base, exponent); }

/*@man sqrt
 *@module math
 *@group Powers/Roots
 *@sig sqrt(n f64) -> f64
 *@desc Returns the square root of n. Panics at runtime if n is negative.
 *@example
 *   import @math
 *   println(math.sqrt(9.0))
 *   println(math.sqrt(2.0))
 *@end
 */
static inline double gray_math_sqrt(double value) {
    if (value < 0) gray_panic_code("P0064", "math.sqrt() requires a non-negative number, got %g", value);
    return sqrt(value);
}

/*@man cbrt
 *@module math
 *@group Powers/Roots
 *@sig cbrt(n f64) -> f64
 *@desc Returns the cube root of n.
 *@example
 *   import @math
 *   println(math.cbrt(27.0))
 *@end
 */
static inline double gray_math_cbrt(double value) { return cbrt(value); }

/*@man hypot
 *@module math
 *@group Powers/Roots
 *@sig hypot(x f64, y f64) -> f64
 *@desc Returns the hypotenuse of a right triangle with legs x and y (sqrt(x^2 + y^2)).
 *@example
 *   import @math
 *   println(math.hypot(3.0, 4.0))
 *@end
 */
static inline double gray_math_hypot(double x_length, double y_length) { return hypot(x_length, y_length); }

/*@man exp
 *@module math
 *@group Powers/Roots
 *@sig exp(n f64) -> f64
 *@desc Returns e raised to the power n.
 *@example
 *   import @math
 *   println(math.exp(1.0))
 *@end
 */
static inline double gray_math_exp(double value) { return exp(value); }

/*@man exp2
 *@module math
 *@group Powers/Roots
 *@sig exp2(n f64) -> f64
 *@desc Returns 2 raised to the power n.
 *@example
 *   import @math
 *   println(math.exp2(8.0))
 *@end
 */
static inline double gray_math_exp2(double value) { return exp2(value); }

/*@man log
 *@module math
 *@group Logarithms
 *@sig log(n f64) -> f64
 *@desc Returns the natural (base-e) logarithm of n. Panics if n <= 0.
 *@example
 *   import @math
 *   println(math.log(math.E))
 *@end
 */
static inline double gray_math_log(double value) {
    if (value <= 0) gray_panic_code("P0065", "math.log() requires a positive number, got %g", value);
    return log(value);
}

/*@man log2
 *@module math
 *@group Logarithms
 *@sig log2(n f64) -> f64
 *@desc Returns the base-2 logarithm of n. Panics if n <= 0.
 *@example
 *   import @math
 *   println(math.log2(8.0))
 *@end
 */
static inline double gray_math_log2(double value) {
    if (value <= 0) gray_panic_code("P0066", "math.log2() requires a positive number, got %g", value);
    return log2(value);
}

/*@man log10
 *@module math
 *@group Logarithms
 *@sig log10(n f64) -> f64
 *@desc Returns the base-10 logarithm of n. Panics if n <= 0.
 *@example
 *   import @math
 *   println(math.log10(100.0))
 *@end
 */
static inline double gray_math_log10(double value) {
    if (value <= 0) gray_panic_code("P0067", "math.log10() requires a positive number, got %g", value);
    return log10(value);
}

/*@man log_base
 *@module math
 *@group Logarithms
 *@sig log_base(value f64, base f64) -> f64
 *@desc Returns the logarithm of value in the given base.
 *@example
 *   import @math
 *   println(math.log_base(8.0, 2.0))
 *@end
 */
static inline double gray_math_log_base(double value, double base) { return log(value) / log(base); }

/*@man sin
 *@module math
 *@group Trigonometry
 *@sig sin(rad f64) -> f64
 *@desc Returns the sine of an angle in radians.
 *@example
 *   import @math
 *   println(math.sin(math.PI / 2.0))
 *@end
 */
static inline double gray_math_sin(double radians) { return sin(radians); }

/*@man cos
 *@module math
 *@group Trigonometry
 *@sig cos(rad f64) -> f64
 *@desc Returns the cosine of an angle in radians.
 *@example
 *   import @math
 *   println(math.cos(0.0))
 *@end
 */
static inline double gray_math_cos(double radians) { return cos(radians); }

/*@man tan
 *@module math
 *@group Trigonometry
 *@sig tan(rad f64) -> f64
 *@desc Returns the tangent of an angle in radians.
 *@example
 *   import @math
 *   println(math.tan(math.PI / 4.0))
 *@end
 */
static inline double gray_math_tan(double radians) { return tan(radians); }

/*@man asin
 *@module math
 *@group Trigonometry
 *@sig asin(n f64) -> f64
 *@desc Returns the arc sine in radians. Panics if n is outside [-1, 1].
 *@example
 *   import @math
 *   println(math.asin(1.0))
 *@end
 */
static inline double gray_math_asin(double value) {
    if (value < -1.0 || value > 1.0) gray_panic_code("P0068", "math.asin() requires value in [-1, 1], got %g", value);
    return asin(value);
}

/*@man acos
 *@module math
 *@group Trigonometry
 *@sig acos(n f64) -> f64
 *@desc Returns the arc cosine in radians. Panics if n is outside [-1, 1].
 *@example
 *   import @math
 *   println(math.acos(1.0))
 *@end
 */
static inline double gray_math_acos(double value) {
    if (value < -1.0 || value > 1.0) gray_panic_code("P0069", "math.acos() requires value in [-1, 1], got %g", value);
    return acos(value);
}

/*@man atan
 *@module math
 *@group Trigonometry
 *@sig atan(n f64) -> f64
 *@desc Returns the arc tangent in radians.
 *@example
 *   import @math
 *   println(math.atan(1.0))
 *@end
 */
static inline double gray_math_atan(double value) { return atan(value); }

/*@man atan2
 *@module math
 *@group Trigonometry
 *@sig atan2(y f64, x f64) -> f64
 *@desc Returns the arc tangent of y/x in radians, using the signs of both to determine quadrant.
 *@example
 *   import @math
 *   println(math.atan2(1.0, 1.0))
 *@end
 */
static inline double gray_math_atan2(double y_coordinate, double x_coordinate) { return atan2(y_coordinate, x_coordinate); }

/*@man sinh
 *@module math
 *@group Trigonometry
 *@sig sinh(n f64) -> f64
 *@desc Returns the hyperbolic sine of n.
 *@example
 *   import @math
 *   println(math.sinh(1.0))
 *@end
 */
static inline double gray_math_sinh(double value) { return sinh(value); }

/*@man cosh
 *@module math
 *@group Trigonometry
 *@sig cosh(n f64) -> f64
 *@desc Returns the hyperbolic cosine of n.
 *@example
 *   import @math
 *   println(math.cosh(0.0))
 *@end
 */
static inline double gray_math_cosh(double value) { return cosh(value); }

/*@man tanh
 *@module math
 *@group Trigonometry
 *@sig tanh(n f64) -> f64
 *@desc Returns the hyperbolic tangent of n.
 *@example
 *   import @math
 *   println(math.tanh(1.0))
 *@end
 */
static inline double gray_math_tanh(double value) { return tanh(value); }

/*@man deg_to_rad
 *@module math
 *@group Trigonometry
 *@sig deg_to_rad(deg f64) -> f64
 *@desc Converts degrees to radians.
 *@example
 *   import @math
 *   println(math.deg_to_rad(180.0))
 *@end
 */
static inline double gray_math_deg_to_rad(double degrees) { return degrees * 3.14159265358979323846 / 180.0; }

/*@man rad_to_deg
 *@module math
 *@group Trigonometry
 *@sig rad_to_deg(rad f64) -> f64
 *@desc Converts radians to degrees.
 *@example
 *   import @math
 *   println(math.rad_to_deg(math.PI))
 *@end
 */
static inline double gray_math_rad_to_deg(double radians) { return radians * 180.0 / 3.14159265358979323846; }

/*@man is_even
 *@module math
 *@group Properties
 *@sig is_even(n i64) -> bool
 *@desc Returns true if n is even.
 *@example
 *   import @math
 *   println(math.is_even(4))
 *@end
 */
static inline bool gray_math_is_even(int64_t value) { return value % 2 == 0; }

/*@man is_odd
 *@module math
 *@group Properties
 *@sig is_odd(n i64) -> bool
 *@desc Returns true if n is odd.
 *@example
 *   import @math
 *   println(math.is_odd(3))
 *@end
 */
static inline bool gray_math_is_odd(int64_t value) { return value % 2 != 0; }

/*@man is_infinite
 *@module math
 *@group Properties
 *@sig is_infinite(n f64) -> bool
 *@desc Returns true if n is positive or negative infinity.
 *@example
 *   import @math
 *   println(math.is_infinite(math.INF))
 *@end
 */
static inline bool gray_math_is_infinite(double value) { return isinf(value); }

/*@man is_nan
 *@module math
 *@group Properties
 *@sig is_nan(n f64) -> bool
 *@desc Returns true if n is NaN (Not a Number).
 *@example
 *   import @math
 *   mut nan_val f64 = math.INF - math.INF
 *   println(math.is_nan(nan_val))
 *@end
 */
static inline bool gray_math_is_nan(double value) { return isnan(value); }

/*@man is_finite
 *@module math
 *@group Properties
 *@sig is_finite(n f64) -> bool
 *@desc Returns true if n is a finite number (not infinite or NaN).
 *@example
 *   import @math
 *   println(math.is_finite(3.14))
 *@end
 */
static inline bool gray_math_is_finite(double value) { return !isinf(value) && !isnan(value); }

/*@man factorial
 *@module math
 *@group Statistical
 *@sig factorial(n i64) -> i64
 *@desc Returns n! (n factorial). n must be non-negative. Panics on negative input.
 *@example
 *   import @math
 *   println(math.factorial(5))
 *@end
 */
int64_t gray_math_factorial(int64_t number);

/*@man gcd
 *@module math
 *@group Statistical
 *@sig gcd(a i64, b i64) -> i64
 *@desc Returns the greatest common divisor of a and b.
 *@example
 *   import @math
 *   println(math.gcd(12, 8))
 *@end
 */
int64_t gray_math_gcd(int64_t left, int64_t right);

/*@man lcm
 *@module math
 *@group Statistical
 *@sig lcm(a i64, b i64) -> i64
 *@desc Returns the least common multiple of a and b.
 *@example
 *   import @math
 *   println(math.lcm(4, 6))
 *@end
 */
int64_t gray_math_lcm(int64_t left, int64_t right);

/*@man is_prime
 *@module math
 *@group Statistical
 *@sig is_prime(n i64) -> bool
 *@desc Returns true if n is a prime number.
 *@example
 *   import @math
 *   println(math.is_prime(7))
 *   println(math.is_prime(9))
 *@end
 */
bool gray_math_is_prime(int64_t number);

/*@man lerp
 *@module math
 *@group Utility
 *@sig lerp(a f64, b f64, t f64) -> f64
 *@desc Linearly interpolates between a and b by factor t. t=0 returns a, t=1 returns b.
 *@example
 *   import @math
 *   println(math.lerp(0.0, 10.0, 0.5))
 *@end
 */
static inline double gray_math_lerp(double start, double end, double fraction) {
    if (fraction == 0.0) return start;
    if (fraction == 1.0) return end;

    /* Opposite signs can overflow the difference. At the midpoint, add
     * before halving so even opposite subnormal values cancel exactly. */
    if ((start < 0 && end > 0) || (start > 0 && end < 0)) {
        if (fraction == 0.5) return (start + end) * 0.5;
        return (1.0 - fraction) * start + fraction * end;
    }
    /* Interpolate from the nearer endpoint to limit cancellation. */
    if (fraction > 0.5 && fraction < 1.0)
        return end + (start - end) * (1.0 - fraction);
    return start + (end - start) * fraction;
}

/* Represent a difference as a fraction times a power of two, even when
 * the distance between finite endpoints exceeds the largest double. */
static inline double gray_math_scaled_difference(double a, double b, int *exponent) {
    if ((a >= 0) == (b >= 0) || (fabs(a) <= DBL_MAX * 0.5 && fabs(b) <= DBL_MAX * 0.5))
        return frexp(a - b, exponent);
    double fraction = frexp(a * 0.5 - b * 0.5, exponent);
    (*exponent)++;
    return fraction;
}

/*@man remap
 *@module math
 *@group Utility
 *@sig remap(v f64, in_lo f64, in_hi f64, out_lo f64, out_hi f64) -> f64
 *@desc Linearly maps v from the range [in_lo, in_hi] onto [out_lo, out_hi] without clamping. Pairs with lerp. Panics if in_lo equals in_hi.
 *@example
 *   import @math
 *   println(math.remap(5.0, 0.0, 10.0, 0.0, 100.0))
 *@end
 */
static inline double gray_math_remap(double value, double in_lo, double in_hi,
                                     double out_lo, double out_hi) {
    if (in_lo == in_hi) {
        gray_panic_code("P0122", "math.remap: input range is empty (in_lo == in_hi)");
    }
    if (!gray_math_is_finite(value) || !gray_math_is_finite(in_lo) || !gray_math_is_finite(in_hi) ||
        !gray_math_is_finite(out_lo) || !gray_math_is_finite(out_hi))
        return out_lo + (value - in_lo) * (out_hi - out_lo) / (in_hi - in_lo);
    if (in_lo == out_lo && in_hi == out_hi) return value;
    if (value == in_lo || out_lo == out_hi) return out_lo;
    if (value == in_hi) return out_hi;

    int offset_exp, input_exp, output_exp;
    double offset = gray_math_scaled_difference(value, in_lo, &offset_exp);
    double input = gray_math_scaled_difference(in_hi, in_lo, &input_exp);
    int shift = offset_exp - input_exp;
    /* Use lerp for ordinary fractions. For extreme ratios, combine the
     * output scale before rounding the fraction to zero or infinity. */
    if (shift >= DBL_MIN_EXP && shift <= 0)
        return gray_math_lerp(out_lo, out_hi, ldexp(offset / input, shift));

    double output = gray_math_scaled_difference(out_hi, out_lo, &output_exp);
    double scaled = (offset / input) * output;
    int exponent = shift + output_exp;
    if (exponent >= DBL_MAX_EXP)
        return 2.0 * (out_lo * 0.5 + ldexp(scaled, exponent - 1));
    return out_lo + ldexp(scaled, exponent);
}

/*@man approx_equal
 *@module math
 *@group Comparison
 *@sig approx_equal(a f64, b f64, epsilon f64) -> bool
 *@desc Returns true if the absolute difference between a and b is at most epsilon.
 *@example
 *   import @math
 *   println(math.approx_equal(0.1 + 0.2, 0.3, 0.0001))
 *@end
 */
static inline bool gray_math_approx_equal(double left, double right, double epsilon) {
    return fabs(left - right) <= epsilon;
}

/* Preserve integer magnitudes until subtraction. Two adjacent coordinates
 * can round to the same double, and their difference can exceed a signed
 * integer even when both coordinates fit. */
typedef struct {
    gray_u256 magnitude;
    bool negative;
    bool floating;
    double real;
} GrayMathCoordinate;

static inline GrayMathCoordinate gray_coord_f64(double value) {
    return (GrayMathCoordinate){.floating = true, .real = value};
}

static inline GrayMathCoordinate gray_coord_u256(gray_u256 value) {
    return (GrayMathCoordinate){.magnitude = value};
}

static inline GrayMathCoordinate gray_coord_i256(gray_i256 value) {
    bool negative = gray_i256_is_neg(value);
    if (negative) value = gray_i256_neg(value);
    GrayMathCoordinate result = {.negative = negative};
    memcpy(&result.magnitude, &value, sizeof(value));
    return result;
}

static inline GrayMathCoordinate gray_coord_i128(gray_i128 value) {
    return gray_coord_i256(gray_i256_from_i128(value));
}

static inline GrayMathCoordinate gray_coord_u128(gray_u128 value) {
    return gray_coord_u256(gray_u256_from_u128(value));
}

static inline GrayMathCoordinate gray_coord_i64(int64_t value) {
    uint64_t magnitude = value < 0 ? 0 - (uint64_t)value : (uint64_t)value;
    return (GrayMathCoordinate){.magnitude = gray_u256_from_u64(magnitude), .negative = value < 0};
}

static inline GrayMathCoordinate gray_coord_u64(uint64_t value) {
    return gray_coord_u256(gray_u256_from_u64(value));
}

#define GRAY_MATH_COORD(value) _Generic((value), \
    float: gray_coord_f64, double: gray_coord_f64, \
    unsigned int: gray_coord_u64, unsigned long: gray_coord_u64, unsigned long long: gray_coord_u64, \
    gray_i128: gray_coord_i128, gray_u128: gray_coord_u128, \
    gray_i256: gray_coord_i256, gray_u256: gray_coord_u256, \
    default: gray_coord_i64)(value)

static inline double gray_coord_value(GrayMathCoordinate point) {
    if (point.floating) return point.real;
    double magnitude = gray_u256_to_f64(point.magnitude);
    return point.negative ? -magnitude : magnitude;
}

static inline double gray_coord_delta(GrayMathCoordinate a, GrayMathCoordinate b) {
    /* Opposite signs cannot cancel. Adding their magnitudes in an integer
     * could overflow even a u256. */
    if (a.floating || b.floating || a.negative != b.negative)
        return gray_coord_value(b) - gray_coord_value(a);
    gray_u256 x = a.magnitude, y = b.magnitude;
    return gray_u256_to_f64(gray_u256_lt(x, y) ? gray_u256_sub(y, x) : gray_u256_sub(x, y));
}

/*@man distance
 *@module math
 *@group Utility
 *@sig distance(x1 f64, y1 f64, x2 f64, y2 f64) -> f64
 *@desc Returns the Euclidean distance between two 2D points (x1, y1) and (x2, y2).
 *@example
 *   import @math
 *   println(math.distance(0.0, 0.0, 3.0, 4.0))
 *@end
 */
#define gray_math_distance(x1, y1, x2, y2) \
    hypot(gray_coord_delta(GRAY_MATH_COORD(x1), GRAY_MATH_COORD(x2)), \
          gray_coord_delta(GRAY_MATH_COORD(y1), GRAY_MATH_COORD(y2)))

/*@man mod
 *@module math
 *@group Arithmetic
 *@sig mod(x f64, y f64) -> f64
 *@desc Returns the floating-point remainder of x divided by y, carrying the sign of x.
 *@example
 *   import @math
 *   println(math.mod(7.5, 2.0))
 *@end
 */
static inline double gray_math_mod(double dividend, double divisor) {
    return fmod(dividend, divisor);
}

/*@man copysign
 *@module math
 *@group Arithmetic
 *@sig copysign(x f64, y f64) -> f64
 *@desc Returns the magnitude of x with the sign of y.
 *@example
 *   import @math
 *   println(math.copysign(3.0, -1.0))
 *@end
 */
static inline double gray_math_copysign(double magnitude, double sign_source) {
    return copysign(magnitude, sign_source);
}

/*@man fma
 *@module math
 *@group Arithmetic
 *@sig fma(x f64, y f64, z f64) -> f64
 *@desc Fused multiply-add: computes x * y + z with a single rounding step, which is more accurate than writing the two operations separately.
 *@example
 *   import @math
 *   println(math.fma(2.0, 3.0, 1.0))
 *@end
 */
static inline double gray_math_fma(double multiplicand, double multiplier, double addend) {
    return fma(multiplicand, multiplier, addend);
}

/* Integer and fractional halves of a floating-point value, in destructuring order. */
typedef struct { double v0; double v1; } GrayMathModf;

/*@man modf
 *@module math
 *@group Arithmetic
 *@sig modf(x f64) -> (f64, f64)
 *@desc Splits x into its integer and fractional parts, both carrying the sign of x.
 *@example
 *   import @math
 *   mut whole, frac = math.modf(3.75)
 *   println(whole)
 *   println(frac)
 *@end
 */
GrayMathModf gray_math_modf(double value);

/*@man is_power_of_two
 *@module math
 *@group Integer
 *@sig is_power_of_two(n i64) -> bool
 *@desc Returns true if n is a positive power of two. Zero and negative values are not.
 *@example
 *   import @math
 *   println(math.is_power_of_two(64))
 *@end
 */
bool gray_math_is_power_of_two(int64_t number);

/*@man next_power_of_two
 *@module math
 *@group Integer
 *@sig next_power_of_two(n i64) -> i64
 *@desc Returns the smallest power of two greater than or equal to n, or 1 when n is zero or negative. Panics if the result would exceed MAX_I64.
 *@example
 *   import @math
 *   println(math.next_power_of_two(100))
 *@end
 */
int64_t gray_math_next_power_of_two(int64_t number);

/*@man PI
 *@module math
 *@group Constants
 *@kind const
 *@sig 3.14159265358979323846
 *@desc Pi — the ratio of a circle's circumference to its diameter.
 *@end
 */

/*@man E
 *@module math
 *@group Constants
 *@kind const
 *@sig 2.71828182845904523536
 *@desc Euler's number — the base of the natural logarithm.
 *@end
 */

/*@man PHI
 *@module math
 *@group Constants
 *@kind const
 *@sig 1.61803398874989484820
 *@desc The golden ratio.
 *@end
 */

/*@man SQRT2
 *@module math
 *@group Constants
 *@kind const
 *@sig 1.41421356237309504880
 *@desc The square root of 2.
 *@end
 */

/*@man LN2
 *@module math
 *@group Constants
 *@kind const
 *@sig 0.69314718055994530942
 *@desc The natural logarithm of 2.
 *@end
 */

/*@man LN10
 *@module math
 *@group Constants
 *@kind const
 *@sig 2.30258509299404568402
 *@desc The natural logarithm of 10.
 *@end
 */

/*@man TAU
 *@module math
 *@group Constants
 *@kind const
 *@sig 6.28318530717958647692
 *@desc Tau — equal to 2 * PI.
 *@end
 */

/*@man INF
 *@module math
 *@group Constants
 *@kind const
 *@sig +Inf
 *@desc Positive infinity.
 *@end
 */

/*@man NEG_INF
 *@module math
 *@group Constants
 *@kind const
 *@sig -Inf
 *@desc Negative infinity.
 *@end
 */

/*@man EPSILON
 *@module math
 *@group Constants
 *@kind const
 *@sig 2.2204460492503131e-16
 *@desc The difference between 1.0 and the next larger f64.
 *@end
 */

/*@man MAX_I64
 *@module math
 *@group Constants
 *@kind const
 *@sig 9223372036854775807
 *@desc The largest value an i64 can hold.
 *@end
 */

/*@man MIN_I64
 *@module math
 *@group Constants
 *@kind const
 *@sig -9223372036854775808
 *@desc The smallest value an i64 can hold.
 *@end
 */

/*@man MAX_F64
 *@module math
 *@group Constants
 *@kind const
 *@sig 1.7976931348623157e308
 *@desc The largest finite value an f64 can hold.
 *@end
 */

/*@man MIN_F64
 *@module math
 *@group Constants
 *@kind const
 *@sig -1.7976931348623157e308
 *@desc The smallest (most negative) finite value an f64 can hold.
 *@end
 */

#endif
