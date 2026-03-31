#include "InstanceTosp.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>

namespace fs = std::filesystem;

void InstanceTosp::setCapacity(unsigned int c)
{
    capacity = c;
}

bool InstanceTosp::loadFromPath(const std::string& pathStr)
{
    fs::path path(pathStr);

    // -------------------------------
    // Case 1: path is a file
    // -------------------------------
    if (fs::is_regular_file(path)) {
        std::cout << "Reading instance: " << path << std::endl;
        return loadFromFile(path.string());
    }

    // -------------------------------
    // Case 2: path is a directory
    // -------------------------------
    if (!fs::is_directory(path)) {
        std::cerr << "Invalid path: " << pathStr << std::endl;
        return false;
    }

    // 2.a – search for A1-* files directly
    for (const auto& entry : fs::directory_iterator(path)) {
        if (!entry.is_regular_file()) continue;

        std::string fname = entry.path().filename().string();
        if (fname.rfind("A1-", 0) != 0) continue;

        std::cout << "Reading instance: " << entry.path() << std::endl;
        return loadFromFile(entry.path().string());
    }

    // 2.b – recursive search
    for (const auto& entry : fs::recursive_directory_iterator(path)) {
        if (!entry.is_regular_file()) continue;

        std::string fname = entry.path().filename().string();
        if (fname.rfind("A1-", 0) != 0) continue;

        std::cout << "Reading instance: " << entry.path() << std::endl;
        return loadFromFile(entry.path().string());
    }

    std::cerr << "No valid instance found in " << pathStr << std::endl;
    return false;
}

bool InstanceTosp::loadFromFile(const std::string& filename)
{   
    instance_path = filename;
    
    std::ifstream in(filename);
    if (!in) {
        std::cerr << "Error opening " << filename << std::endl;
        return false;
    }

    std::vector<int> raw_data;
    int value;
    while (in >> value)
        raw_data.push_back(value);

    if (raw_data.size() < 3) {
        std::cerr << "Invalid file format" << std::endl;
        return false;
    }

    n_jobs   = raw_data[0];
    n_tools  = raw_data[1];
    capacity = raw_data[2];

    // 0-based allocation
    jobsTools.assign(n_jobs, {});
    toolsJobs.assign(n_tools, {});
    job_Ntools_ti.assign(n_jobs, 0);

    for (int tool = 0; tool < (int)n_tools; ++tool)
    {
        for (int job = 0; job < (int)n_jobs; ++job)
        {
            int pos = 3 + tool * n_jobs + job;
            if (pos >= (int)raw_data.size()) {
                std::cerr << "Invalid matrix size" << std::endl;
                return false;
            }

            if (raw_data[pos] == 1) {
                jobsTools[job].push_back(tool);
                toolsJobs[tool].push_back(job);
            }
        }
    }

    for (int j = 0; j < (int)n_jobs; ++j)
        job_Ntools_ti[j] = jobsTools[j].size();

    return true;
}


bool InstanceTosp::canAddJob(const ToolSet& toolsS, int job) const
{

    int newTools = 0;

    for (int t : jobsTools[job])
    {
        if (toolsS.count(t) == 0)
        {
            ++newTools;

            // Early exit: capacity exceeded
            if ((int)toolsS.size() + newTools > capacity)
                return false;
        }
    }
    return true;
}


const std::vector<int>& InstanceTosp::getToolsOfJob(int jobId) const
{
    return jobsTools[jobId];
}

void InstanceTosp::print_summary() const
{
    std::cout << "----------------------------------\n";
    std::cout << "Instance summary\n";
    std::cout << "Jobs     : " << n_jobs << "\n";
    std::cout << "Tools    : " << n_tools << "\n";
    std::cout << "Capacity : " << capacity << "\n";
    std::cout << "----------------------------------\n";
}

void InstanceTosp::print() const
{
    print_summary();

    for (int job = 0; job < (int)n_jobs; ++job)
    {
        int nb_tools = jobsTools[job].size();

        std::cout << "Job " << job << " -> Tools: ";
        for (int tool : jobsTools[job])
            std::cout << tool << " ";

        if (nb_tools > (int)capacity) {
            std::cout << "  <-- WARNING: exceeds capacity (" 
                      << nb_tools << " > " << capacity << ")";
        }

        std::cout << "\n";
    }

    std::cout << "----------------------------------\n";
}


