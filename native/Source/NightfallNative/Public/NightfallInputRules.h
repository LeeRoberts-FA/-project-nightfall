#pragma once

#include <algorithm>
#include <cmath>

namespace Nightfall::Input
{
inline float ApplyStickDeadZone(float Value, float DeadZone)
{
    if (!std::isfinite(Value))
    {
        return 0.f;
    }

    const float Threshold = std::isfinite(DeadZone) ? std::clamp(DeadZone, 0.f, .95f) : .12f;
    const float Magnitude = std::min(std::abs(Value), 1.f);
    if (Magnitude <= Threshold)
    {
        return 0.f;
    }

    return std::copysign((Magnitude - Threshold) / (1.f - Threshold), Value);
}
}
