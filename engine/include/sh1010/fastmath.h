// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// The two functions the voices' filters need each sample, for every voice
// at once (see VcfBank): exp2 for the cutoff and tan for the coefficient.
// The maths library's are calls, which keep a loop over the voices from
// becoming vector code; these are polynomials in float, as exact as a float
// is.
#pragma once

#include <bit>
#include <cstdint>

namespace sh1010 {

// 2^x to a part in 10^6 for |x| below 100: no branch and no call, so that a loop over the voices becomes
// vector code.
inline float fastExp2f(float x) {
    x = x < -100.0f ? -100.0f : (x > 100.0f ? 100.0f : x);
    auto n = static_cast<int32_t>(x);
    n -= static_cast<float>(n) > x ? 1 : 0;
    const float t = (x - static_cast<float>(n) - 0.5f) * 0.693147180559945f;
    float p = 1.0f / 5040.0f;
    p = p * t + 1.0f / 720.0f;
    p = p * t + 1.0f / 120.0f;
    p = p * t + 1.0f / 24.0f;
    p = p * t + 1.0f / 6.0f;
    p = p * t + 0.5f;
    p = p * t + 1.0f;
    p = p * t + 1.0f;
    return 1.41421356237f * p * std::bit_cast<float>(static_cast<uint32_t>(n + 127) << 23);
}

// tan(x) for 0 <= x <= 1.45 (the filter's cutoff below 0.46 of the rate): the quotient of the series of sin
// and cos.
inline float fastTanf(float x) {
    const float x2 = x * x;
    float s = -1.0f / 1307674368000.0f;
    s = s * x2 + 1.0f / 6227020800.0f;
    s = s * x2 - 1.0f / 39916800.0f;
    s = s * x2 + 1.0f / 362880.0f;
    s = s * x2 - 1.0f / 5040.0f;
    s = s * x2 + 1.0f / 120.0f;
    s = s * x2 - 1.0f / 6.0f;
    s = (s * x2 + 1.0f) * x;
    float c = 1.0f / 20922789888000.0f;
    c = c * x2 - 1.0f / 87178291200.0f;
    c = c * x2 + 1.0f / 479001600.0f;
    c = c * x2 - 1.0f / 3628800.0f;
    c = c * x2 + 1.0f / 40320.0f;
    c = c * x2 - 1.0f / 720.0f;
    c = c * x2 + 1.0f / 24.0f;
    c = c * x2 - 0.5f;
    c = c * x2 + 1.0f;
    return s / c;
}

} // namespace sh1010
