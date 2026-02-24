#pragma once

#include <algorithm>  
#include <vector>
#include <set>
#include <map>


template <typename StartFunc, typename ScoreFunc>
std::vector<ToolSet> RunOptimizationScip::buildGroupsGreedy(
    StartFunc startScore,
    ScoreFunc score,
    std::vector<ToolSet>& allConfigs,
    std::map<int, std::vector<int>>& jobCoveringConfigs)
{
    std::vector<ToolSet> newConfigs;

    std::set<ToolSet> knownConfigs(
        allConfigs.begin(), allConfigs.end()
    );

    std::set<int> unusedJobs(
        allJobsIndices.begin(), allJobsIndices.end()
    );

    while (!unusedJobs.empty())
    {
        /* ---------- 1) choose first job (generic) ---------- */

        std::vector<int> S;      // empty
        ToolSet toolsS;          // empty

        int startJob = -1;
        double bestScore = -1e100;

        for (int j : unusedJobs)
        {
            double s = startScore(S, toolsS, j, unusedJobs);
            if (s > bestScore)
            {
                bestScore = s;
                startJob = j;
            }
        }

        if (startJob == -1)
            break;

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

        newConfigs.push_back(toolsS);

        if (knownConfigs.insert(toolsS).second)
        {
            int idx = allConfigs.size();
            allConfigs.push_back(toolsS);

            for (int j : S)
                jobCoveringConfigs[j].push_back(idx);
        }
    }

    return newConfigs;
}


