#pragma once
#include <vector>
#include <map>
#include <algorithm>
#include <ilcplex/ilocplex.h>
#include "InstanceTosp.hpp"

using ToolSet = std::vector<int>;
using ToolCombinationMap = std::map<ToolSet, bool>;

class RunOptimization {
public:
    explicit RunOptimization(const InstanceTosp& inst);

    // Pré-processamento: gera índices e combinações
    void run_optimization();

    // Resolve o Min Set Cover usando CPLEX
    void solveSetCover();

    // Acessores
    const ToolCombinationMap& getToolCombinations() const { return toolCombinations; }
    const std::vector<int>& getAllToolsIndices() const { return allToolsIndices; }
    const std::vector<int>& getAllJobsIndices() const { return allJobsIndices; }
    const std::vector<ToolSet>& getChosenCombinations() const { return chosenCombinations; }

private:
    const InstanceTosp& instance;

    std::vector<int> allToolsIndices;
    std::vector<int> allJobsIndices;
    ToolCombinationMap toolCombinations;

    std::vector<ToolSet> chosenCombinations;

    // Auxiliares
    void extractAllTools();
    void extractAllJobs();
    void generateCombinations(int offset, int k, ToolSet currentCombination, ToolCombinationMap& result);
};

static std::string toolSetToString(const ToolSet& tools)
{
    std::ostringstream oss;
    oss << "{";

    for (size_t i = 0; i < tools.size(); ++i) {
        oss << tools[i];
        if (i + 1 < tools.size())
            oss << ",";
    }

    oss << "}";
    return oss.str();
}
