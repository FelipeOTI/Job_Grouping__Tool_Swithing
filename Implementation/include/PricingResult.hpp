#pragma once
#include <vector>
#include <set>

using ToolSet = std::set<int>;

struct PricingSolution {
    ToolSet tools;
    std::vector<int> jobs;
    double objective;      // sum π_i
};

struct PricingResult {
    double bestObjective = 0.0;
    int nSolutions = 0;
    double runtimeMs = 0.0;
    std::vector<PricingSolution> solutions;
};

