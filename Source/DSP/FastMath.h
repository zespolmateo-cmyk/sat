#pragma once
#include <cmath>

namespace msp
{
    // szybki tanh (aproksymacja Lamberta 7/6, błąd < 1e-4 w całym zakresie po obcięciu)
    inline float fastTanh (float x) noexcept
    {
        if (x > 4.97f)  return 1.0f;
        if (x < -4.97f) return -1.0f;
        const float x2 = x * x;
        const float y = x * (135135.0f + x2 * (17325.0f + x2 * (378.0f + x2)))
                          / (135135.0f + x2 * (62370.0f + x2 * (3150.0f + x2 * 28.0f)));
        return y > 1.0f ? 1.0f : (y < -1.0f ? -1.0f : y);
    }

    // fałdowanie trójkątne == 2/pi * asin (sin (pi/2 * v))
    inline float triFold (float v) noexcept
    {
        float u = v + 1.0f;
        u -= 4.0f * std::floor (u * 0.25f);
        return u < 2.0f ? u - 1.0f : 3.0f - u;
    }
}
