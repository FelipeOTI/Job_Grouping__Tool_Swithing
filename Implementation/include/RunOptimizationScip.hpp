#pragma once

#include "InstanceTosp.hpp"
#include "configVars_struct.hpp"

#include <vector>
#include <map>
#include <set>
#include <sstream>
#include <chrono>

/* SCIP core includes */
#include <scip/scip.h>
#include <scip/scipdefplugins.h>


/**
 * A set of tools (a tool configuration / column).
 */
using ToolSet = std::set<int>;

inline std::string toolSetToString(const ToolSet& T)
{
    std::ostringstream oss;
    bool first = true;
    for (int t : T)
    {
        if (!first) oss << "_";
        oss << t;
        first = false;
    }
    return oss.str();
}

// Help write in the log heuristic results
struct HeuristicResult
{
    std::string name;
    int upperBound;
    double time;
};

/**
 * Auxiliary class to solve a compact Minimum Set Cover
 * formulation of the Tool Switching / Job Grouping problem
 * using SCIP.
 *
 * This class is intended as:
 *  - a baseline exact solver for small instances
 *  - a validation tool for Column Generation results
 */
class RunOptimizationScip{
public:
    /**
     * Constructor.
     * Initializes the SCIP environment and creates an empty problem.
     *
     * @param inst Reference to a problem instance (read-only).
     */
    explicit RunOptimizationScip(const InstanceTosp& inst, bool lpRelaxation = false, const std::string& outputPath = "");

    /**
     * Destructor.
     * Properly frees the SCIP environment.
     */
    ~RunOptimizationScip();

    // Sweeping Procedure Lower Bound
    void getLowerBoundSweepingProcedure();

    /**
    * Generates all feasible tool configurations of size equal
    * to the magazine capacity.
    *
    * WARNING:
    * Full enumeration — only suitable for small instances.
    */
    void generateAllConfigs();

    /**
    * Auxiliary fuction to the greedy procedure
    * to the job grouping.
    */
    template <typename StartFunc, typename ScoreFunc>
    std::vector<ToolSet> buildGroupsGreedy(
        StartFunc startScore,
        ScoreFunc score,
        std::vector<ToolSet>& allConfigs,
        std::map<int, std::vector<int>>& jobCoveringConfigs
    );

    /**
    * Auxiliary fuction to Dietrich procedure
    */
    template <typename ScoreFunc>
    std::vector<ToolSet> buildSingleGroupGreedy(
        int startJob,
        ScoreFunc score,
        std::vector<ToolSet>& allConfigs,
        std::map<int, std::vector<int>>& jobCoveringConfigs
    );

    // If we are solving LP or MIP
    bool solveLPRelaxation;

    // Path helper to write on result file
    std::string outputFilePath;

    // Function to write results on the outputFilePath file
    void writeResults(
        const std::string& modelName,
        const std::string& type,
        double bestUP,
        double lowerBound,
        int nodes,
        double solveTime
    );

    /**
    * Generates  tool configurations with 7 greedy procedures
    * to the job grouping.
    */
    void generateHeuristicConfigs();

    /**
    * Generates  tool configurations with Dietrich procedure
    */
    void generateDietrichConfigs();

    // Write in log file best heristic UP
    void writeBestHeuristic();

    /**
     * Builds and solves a compact Minimum Set Cover model
     * using SCIP, based on the previously generated combinations.
     */
    virtual void solveExact(int timeLimitSeconds);

    // Compute promissing Ryan-Foster pairs to branch from an solved LP 
    void computePromisingPairsFromLP();

    /**
     * Solves Min Set Cover resticted version with 
     * using SCIP, based on the previously generated combinations.
     */
    void solveSetCoverHeuristic();

    /**
     * Returns the list of tool combinations selected
     * in the optimal solution.
     */
    const std::vector<ToolSet>& getChosenCombinations() const{
        return chosenCombinations;};

    // List with all heuristics results
    std::vector<HeuristicResult> heuristicResults;

    // Best UB founded
    int bestSol_val;

    // Best Solution founded
    std::vector<ToolSet> bestSol_var;

    // Best LB founded
    int best_LB;

    /** Reference to the problem instance */
    const InstanceTosp& instance;

    /** Indices of all tools */
    std::vector<int> allToolsIndices;

    /** Indices of all jobs */
    std::vector<int> allJobsIndices;

    /** Tool combinations selected in the optimal solution */
    std::vector<ToolSet> chosenCombinations;

    /** Vector with all toolsets in indexable form */
    std::vector<ToolSet> allConfigs;

    /** job -> list of index of ToolSets that covers the job */
    std::map<int, std::vector<int>> jobCoveringConfigs;

    /** SCIP environment pointer */
    SCIP* scip = nullptr;

    /** SCIP pointer to constrains */
    std::vector<SCIP_CONS*> jobCoverConss;   

    /** SCIP pointer to variables configs */
    std::vector<configVars_struct> configVars;     

    /* ===== Helper methods ===== */

    /**
     * Extracts all tool indices from the instance.
     */
    void extractAllTools();

    /**
     * Extracts all job indices from the instance.
     */
    void extractAllJobs();

    /**
     * Recursively generates all combinations of k tools.
     *
     * @param offset Current starting index in the tool list
     * @param k      Number of tools still to select
     * @param current Current partial combination
     * @param result Map where combinations are stored
     */
    void generateCombinations(
        int offset,
        int k,
        ToolSet& current,
        std::vector<ToolSet>& result);

};

/* heuristic procedures */
#include "greedy_rules.hpp"
#include "buildGroupsGreedy.hpp"
#include "buildSingleGroupGreedy.hpp"
