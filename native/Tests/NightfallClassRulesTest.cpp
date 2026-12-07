#include "NightfallClassRules.h"

#include <cassert>
#include <cstdint>

int main()
{
    using Nightfall::Classes::GetTuning;
    using Nightfall::Classes::IsValid;
    using Nightfall::Classes::Role;

    assert(IsValid(static_cast<std::uint8_t>(Role::Assault)));
    assert(IsValid(static_cast<std::uint8_t>(Role::Medic)));
    assert(IsValid(static_cast<std::uint8_t>(Role::Heavy)));
    assert(IsValid(static_cast<std::uint8_t>(Role::Scout)));
    assert(!IsValid(4));

    assert(GetTuning(Role::Assault).MaxHealth == 120.f);
    assert(GetTuning(Role::Medic).DamageScale < GetTuning(Role::Assault).DamageScale);
    assert(GetTuning(Role::Heavy).MaxHealth > GetTuning(Role::Assault).MaxHealth);
    assert(GetTuning(Role::Heavy).FireIntervalSeconds > GetTuning(Role::Assault).FireIntervalSeconds);
    assert(GetTuning(Role::Scout).MovementScale > GetTuning(Role::Assault).MovementScale);
    assert(GetTuning(Role::Medic).AbilityCooldownSeconds == 16.f);
    assert(GetTuning(Role::Heavy).AbilityCooldownSeconds == 16.f);
    assert(GetTuning(Role::Scout).AbilityCooldownSeconds == 16.f);
}
