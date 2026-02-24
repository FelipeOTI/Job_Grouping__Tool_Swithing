#pragma once

#include <vector>
#include <set>
#include <unordered_map>
#include <limits>
#include <iostream>

// Adjust this if ToolSet is defined elsewhere
using ToolSet = std::set<int>;

/*
ScoreFunc signature expected by buildGroupsGreedy:

double score(
    const std::vector<int>& S,
    const ToolSet& toolsS,
    int candidateJob,
    const std::set<int>& unusedJobs
);
*/

/* ============================================================
 * 1) Maximal Intersection (MI)
 *    maximize b_i^S
 * ============================================================ */
template <typename Instance>
auto makeScoreMI(const Instance& instance)
{
    return [&](const std::vector<int>&,
               const ToolSet& toolsS,
               int j,
               const std::set<int>& unusedJobs)
    {
        int b = 0;
        for (int t : instance.jobsTools.at(j))
            if (toolsS.count(t))
                ++b;
        return static_cast<double>(b);
    };
}

/* ============================================================
 * 2) Minimal Union (MU)
 *    minimize t_i
 *    (implemented as maximize -t_i)
 * ============================================================ */
template <typename Instance>
auto makeScoreMU(const Instance& instance)
{
    return [&](const std::vector<int>&,
               const ToolSet&,
               int j,
               const std::set<int>& unusedJobs)
    {
        return -static_cast<double>(
            instance.jobsTools.at(j).size()
        );
    };
}

/* ============================================================
 * 3) Maximal Intersection Minimal Union (MIMU)
 *    lexicographic: max b_i^S, then min t_i
 * ============================================================ */
template <typename Instance>
auto makeScoreMIMU(const Instance& instance)
{
    return [&](const std::vector<int>&,
               const ToolSet& toolsS,
               int j,
               const std::set<int>& unusedJobs) 
    {
        int b = 0;
        for (int t : instance.jobsTools.at(j))
            if (toolsS.count(t))
                ++b;

        int ti = instance.jobsTools.at(j).size();

        // Large multiplier enforces lexicographic ordering
        return 1e6 * b - ti;
    };
}

/* ============================================================
 * 4) Whitney & Gaul
 *    maximize (b_i^S + 1) / (t_i + 1)
 * ============================================================ */
template <typename Instance>
auto makeScoreWhitneyGaul(const Instance& instance)
{
    return [&](const std::vector<int>&,
               const ToolSet& toolsS,
               int j,
               const std::set<int>& unusedJobs)
    {   
        int b = 0;
        for (int t : instance.jobsTools.at(j))
            if (toolsS.count(t))
                ++b;

        int ti = instance.jobsTools.at(j).size();

        return static_cast<double>(b + 1)
             / static_cast<double>(ti + 1);
    };
}

/* ============================================================
 * 5) Marginal Gain
 *    maximize p_i^S
 * ============================================================ */
template <typename Instance, typename Optimizer>
auto makeScoreMarginal(const Instance& instance,
                       const Optimizer* self)
{
    return [&](const std::vector<int>&,
               const ToolSet& toolsS,
               int j,
               const std::set<int>& unusedJobs)
    {   
        ToolSet nextTools = toolsS;
        for (int t : instance.jobsTools[j]){
            nextTools.insert(t);
        }

        int count = 0;
        for (int k : unusedJobs)
        {   
            if (k == j) continue;

            if (instance.canAddJob(nextTools, k)){
                ++count;
            }
        }
        return static_cast<double>(count);
    };
}

/* ============================================================
 * 6) Rajagopalan heuristic
 *    w_k = number of unassigned jobs using tool k
 *    r_i = sum_{k in T_i \ S} w_k
 * ============================================================ */
template <typename Instance>
auto makeScoreRajagopalan(const Instance& instance)
{
    return [&](const std::vector<int>&,
               const ToolSet& toolsS,
               int j,
               const std::set<int>& unusedJobs)
    {
        std::unordered_map<int,int> wk;

        for (int u : unusedJobs)
            for (int t : instance.jobsTools.at(u))
                ++wk[t];

        int score = 0;
        for (int t : instance.jobsTools.at(j))
            if (!toolsS.count(t))
                score += wk[t];

        return static_cast<double>(score);
    };
}

/* ============================================================
 * 7) Modified Rajagopalan
 *    w'_k = number of jobs in S using tool k
 * ============================================================ */
template <typename Instance>
auto makeScoreModifiedRajagopalan(const Instance& instance)
{
    return [&](const std::vector<int>& S,
               const ToolSet& toolsS,
               int j,
               const std::set<int>&)
    {
        std::unordered_map<int,int> wk;

        for (int s : S)
            for (int t : instance.jobsTools.at(s))
                ++wk[t];

        int score = 0;
        for (int t : instance.jobsTools.at(j))
            if (!toolsS.count(t))
                score += wk[t];

        return static_cast<double>(score);
    };
}


/* ============================================================
 * Rule to select the first job of a group
 *    max t_i Number of tools required to process job i 
 * ============================================================ */
template <typename Instance>
auto makeStartMaxTi(const Instance& instance)
{
    return [&](const std::vector<int>& S,
               const ToolSet& toolsS,
               int j,
               const std::set<int>&)
    {
    return static_cast<double>(instance.jobsTools[j].size());
    };
};




inline auto makeScoreDietrich(
    const InstanceTosp& instance
)
{
    return [&](const std::vector<int>&,
               const ToolSet& toolsS,
               int j,
               const std::set<int>& unusedJobs)
    {
        /* ---- t_i ---- */
        int ti = instance.jobsTools[j].size();

        /* ---- b_i^S ---- */
        int bSi = 0;
        for (int t : instance.jobsTools[j])
            if (toolsS.count(t))
                ++bSi;

        int denom = ti - bSi;

        /* ---- p_i^S ---- */
        ToolSet nextTools = toolsS;
        for (int t : instance.jobsTools[j])
            nextTools.insert(t);

        int pSi = 0;
        for (int k : unusedJobs)
        {
            if (k == j) continue;
            if (instance.canAddJob(nextTools, k))
                ++pSi;
        }

        /* ---- score ---- */
        if (denom <= 0)
            return std::numeric_limits<double>::infinity();

        return static_cast<double>(pSi)
             / static_cast<double>(denom);
    };
}
