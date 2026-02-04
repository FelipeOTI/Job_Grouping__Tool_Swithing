#pragma once
#include <vector>
#include <map>
#include <string>

class InstanceTosp {
public:
    bool loadFromPath(const std::string& rootDir);
    
    bool loadFromFile(const std::string& filename);

    void setCapacity(unsigned int c);
    void print() const;

    const std::vector<int>& getToolsOfJob(int jobId) const;
    
    unsigned int capacity = 0;
    unsigned int n_jobs = 0;
    unsigned int n_tools = 0;

    // job -> list of tools
    std::map<int, std::vector<int>> jobsTools;

    // tool -> list of jobs
    std::map<int, std::vector<int>> toolsJobs;

    // job -> number of tools needed (t_i)
    std::vector<int> job_Ntools_ti;
};
