#pragma once

#include <algorithm>
#include <cstddef>
#include <vector>

namespace Nightfall::Chunks
{
template <typename Id>
struct FActivationDelta
{
    std::vector<Id> Active;
    std::vector<Id> Activated;
    std::vector<Id> Deactivated;
};

template <typename Id>
FActivationDelta<Id> Reconcile(const std::vector<Id>& Current, const std::vector<Id>& Desired)
{
    FActivationDelta<Id> Delta;
    for (const Id& CandidateId : Desired)
    {
        if (std::find(Delta.Active.begin(), Delta.Active.end(), CandidateId) == Delta.Active.end())
        {
            Delta.Active.push_back(CandidateId);
            if (std::find(Current.begin(), Current.end(), CandidateId) == Current.end())
            {
                Delta.Activated.push_back(CandidateId);
            }
        }
    }

    for (const Id& CurrentId : Current)
    {
        if (std::find(Delta.Active.begin(), Delta.Active.end(), CurrentId) == Delta.Active.end()
            && std::find(Delta.Deactivated.begin(), Delta.Deactivated.end(), CurrentId) == Delta.Deactivated.end())
        {
            Delta.Deactivated.push_back(CurrentId);
        }
    }
    return Delta;
}

template <typename Id>
FActivationDelta<Id> Advance(const std::vector<Id>& Current, const std::vector<Id>& Desired,
    std::size_t ActivationBudget)
{
    FActivationDelta<Id> Delta;
    for (const Id& CandidateId : Desired)
    {
        if (std::find(Delta.Active.begin(), Delta.Active.end(), CandidateId) != Delta.Active.end())
        {
            continue;
        }
        if (std::find(Current.begin(), Current.end(), CandidateId) != Current.end())
        {
            Delta.Active.push_back(CandidateId);
        }
        else if (Delta.Activated.size() < ActivationBudget)
        {
            Delta.Active.push_back(CandidateId);
            Delta.Activated.push_back(CandidateId);
        }
    }

    for (const Id& CurrentId : Current)
    {
        if (std::find(Delta.Active.begin(), Delta.Active.end(), CurrentId) == Delta.Active.end()
            && std::find(Delta.Deactivated.begin(), Delta.Deactivated.end(), CurrentId) == Delta.Deactivated.end())
        {
            Delta.Deactivated.push_back(CurrentId);
        }
    }
    return Delta;
}
}
