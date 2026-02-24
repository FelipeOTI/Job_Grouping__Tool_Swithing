#pragma once

#include <algorithm>  
#include <vector>
#include <set>
#include <map>

template <typename ScoreFunc>
std::vector<ToolSet> RunOptimizationScip::buildSingleGroupGreedy(
    int startJob,
    ScoreFunc score,
    std::vector<ToolSet>& allConfigs,
    std::map<int, std::vector<int>>& jobCoveringConfigs)
{
    std::vector<int> S;     // jobs in the group
    ToolSet toolsS;         // tools in the group
    std::vector<ToolSet> newConfigs;

    /* ---------- 0) initialize unused jobs ---------- */

    std::set<int> unusedJobs(
        allJobsIndices.begin(), allJobsIndices.end()
    );

    if (unusedJobs.count(startJob) == 0)
        return newConfigs; // invalid start job → empty group

    /* ---------- 1) start from given job ---------- */

    S.push_back(startJob);
    for (int t : instance.jobsTools[startJob])
        toolsS.insert(t);

    unusedJobs.erase(startJob);

    /* ---------- 2) greedy extension ---------- */

    while (true)
    {
        int bestJob = -1;
        double bestScore = -1e100;

        for (int j : unusedJobs)
        {
            if (!instance.canAddJob(toolsS, j))
                continue;

            double s = score(S, toolsS, j, unusedJobs);
            if (s > bestScore)
            {
                bestScore = s;
                bestJob = j;
            }
        }

        if (bestJob == -1)
            break;

        S.push_back(bestJob);
        for (int t : instance.jobsTools[bestJob])
            toolsS.insert(t);

        unusedJobs.erase(bestJob);
    }

    /* ---------- 3) register configuration ---------- */

    // check if configuration already exists
    auto it = std::find(allConfigs.begin(), allConfigs.end(), toolsS);

    int idx;
    if (it == allConfigs.end())
    {
        idx = allConfigs.size();
        allConfigs.push_back(toolsS);

        for (int j : S)
            jobCoveringConfigs[j].push_back(idx);
    }
    else
    {
        idx = std::distance(allConfigs.begin(), it);
    }

    newConfigs.push_back(toolsS);

    return newConfigs;
}
