#pragma once

#include <cmath>
#include <cstdint>

namespace Nightfall::Recon
{
inline constexpr std::uint8_t SiteCount = 3;
inline constexpr std::uint8_t CacheCount = 2;
inline constexpr std::uint8_t AllSites = (1 << SiteCount) - 1;
inline constexpr std::uint8_t AllCaches = (1 << CacheCount) - 1;
inline constexpr int SaveVersion = 1;

enum class Difficulty : std::uint8_t { Recruit, Veteran, Nightmare };

struct Tuning
{
    float EnemyHealth;
    float EnemySpeed;
    float EnemyDamage;
    int ExtraPatrols;
};

constexpr Tuning GetTuning(Difficulty Value)
{
    switch (Value)
    {
        case Difficulty::Recruit: return {0.72f, 0.87f, 0.68f, 0};
        case Difficulty::Nightmare: return {1.45f, 1.12f, 1.38f, 2};
        case Difficulty::Veteran: return {1.0f, 1.0f, 1.0f, 1};
    }
    return {1.0f, 1.0f, 1.0f, 1};
}

struct Progress
{
    std::uint8_t Surveyed = 0;
    std::uint8_t Supplies = 0;
    bool Complete = false;

    constexpr bool HasSurvey(std::uint8_t Index) const
    {
        return Index < SiteCount && (Surveyed & (1 << Index)) != 0;
    }

    constexpr bool HasSupplies(std::uint8_t Index) const
    {
        return Index < CacheCount && (Supplies & (1 << Index)) != 0;
    }

    constexpr bool CanExtract() const { return Surveyed == AllSites && !Complete; }

    constexpr bool Survey(std::uint8_t Index)
    {
        if (Complete || Index >= SiteCount || HasSurvey(Index))
        {
            return false;
        }
        Surveyed |= 1 << Index;
        return true;
    }

    constexpr bool Recover(std::uint8_t Index)
    {
        if (Complete || Index >= CacheCount || HasSupplies(Index))
        {
            return false;
        }
        Supplies |= 1 << Index;
        return true;
    }

    constexpr bool Extract()
    {
        if (!CanExtract())
        {
            return false;
        }
        Complete = true;
        return true;
    }

    constexpr bool IsValid() const
    {
        return (Surveyed & ~AllSites) == 0 && (Supplies & ~AllCaches) == 0
            && (!Complete || Surveyed == AllSites);
    }

    constexpr int Reports() const
    {
        return int(HasSurvey(0)) + int(HasSurvey(1)) + int(HasSurvey(2));
    }

    constexpr int Experience() const
    {
        return Reports() * 100 + (int(HasSupplies(0)) + int(HasSupplies(1))) * 40
            + (Complete ? 150 : 0);
    }
};

// NF-GAME-001: decide what a saved checkpoint restores to when an expedition begins.
// Returns false for an invalid checkpoint and leaves Out untouched (the caller keeps its
// current progress). A valid checkpoint whose expedition is already complete restores to a
// fresh default Progress, so the next launch starts a new expedition instead of a world with
// no hostiles and no interactions. Any other valid checkpoint is restored unchanged.
constexpr bool RestoreFromCheckpoint(const Progress& Saved, Progress& Out)
{
    if (!Saved.IsValid())
    {
        return false;
    }
    Out = Saved.Complete ? Progress{} : Saved;
    return true;
}

inline bool InReach(double DistanceSquared, double Range)
{
    return std::isfinite(DistanceSquared) && std::isfinite(Range) && Range > 0
        && DistanceSquared >= 0 && DistanceSquared <= Range * Range;
}
}
