#pragma once
#include <vector>
#include <string>
#include <set>

using ToolSet = std::set<int>;

class InstanceTosp {
public:
    bool loadFromPath(const std::string& rootDir);
    bool loadFromFile(const std::string& filename);

    void setCapacity(unsigned int c);
    void print() const;
    void print_summary() const;

    // jobId in [0, n_jobs)
    const std::vector<int>& getToolsOfJob(int jobId) const;

    unsigned int capacity = 0;
    unsigned int n_jobs = 0;
    unsigned int n_tools = 0;

    // Instance path
    std::string instance_path;

    // job 0..n_jobs-1 -> list of tools 0..n_tools-1
    std::vector<std::vector<int>> jobsTools;

    // tool 0..n_tools-1 -> list of jobs 0..n_jobs-1
    std::vector<std::vector<int>> toolsJobs;

    // job 0..n_jobs-1 -> number of tools
    std::vector<int> job_Ntools_ti;

    // can add all tools required in job in this toolSet
    bool canAddJob(const std::set<int>& toolsS, int job) const;
};
