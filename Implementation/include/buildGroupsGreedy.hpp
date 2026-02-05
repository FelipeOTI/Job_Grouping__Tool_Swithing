#pragma once

#include <algorithm>  
#include <vector>
#include <set>
#include <map>


template <typename ScoreFunc>
std::vector<ToolSet> RunOptimizationScip::buildGroupsGreedy(
    ScoreFunc score,
    std::vector<ToolSet>& allConfigs,
    std::map<int, std::vector<int>>& jobCoveringConfigs)
{
    std::vector<ToolSet> newConfigs;

    /* fast duplicate detection */
    std::set<ToolSet> knownConfigs(
        allConfigs.begin(), allConfigs.end()
    );

    std::set<int> unusedJobs(
        allJobsIndices.begin(), allJobsIndices.end()
    );

    while (!unusedJobs.empty())
    {
        /* 1) start or restart group with job with largest ti */
        int startJob = *std::max_element(
            unusedJobs.begin(), unusedJobs.end(),
            [&](int a, int b) {
                return instance.jobsTools.at(a).size()
                     < instance.jobsTools.at(b).size();
            });

        std::vector<int> S = { startJob };

        /* Tool set of the first job */
        ToolSet toolsS(
            instance.jobsTools.at(startJob).begin(),
            instance.jobsTools.at(startJob).end()
        );

        unusedJobs.erase(startJob);

        /* 2) add in the group iteration */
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
            
            // No jobs cand be added to the group
            if (bestJob == -1)
                break;

            // Add job to group and add tools required
            S.push_back(bestJob);
            for (int t : instance.jobsTools.at(bestJob))
                toolsS.insert(t);

            unusedJobs.erase(bestJob);
        }


        newConfigs.push_back(toolsS);

        /* 3) register configuration if new */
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


