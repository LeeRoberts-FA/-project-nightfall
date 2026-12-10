#pragma once

#include <cstdint>

namespace Nightfall::Classes
{
enum class Role : std::uint8_t { Assault, Medic, Heavy, Scout };

struct Tuning
{
    float MaxHealth;
    float MovementScale;
    float DamageScale;
    float FireIntervalSeconds;
    float AbilityCooldownSeconds;
};

constexpr Tuning GetTuning(Role Value)
{
    switch (Value)
    {
        case Role::Assault: return {120.f, 1.f, 1.f, .14f, 16.f};
        case Role::Medic: return {115.f, .98f, .73f, .14f, 16.f};
        case Role::Heavy: return {165.f, .76f, 1.23f, .27f, 16.f};
        case Role::Scout: return {100.f, 1.27f, .86f, .14f, 16.f};
    }
    return {100.f, 1.f, 1.f, .14f, 16.f};
}

constexpr bool IsValid(std::uint8_t Value)
{
    return Value <= static_cast<std::uint8_t>(Role::Scout);
}
}
