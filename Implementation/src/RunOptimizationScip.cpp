#include "RunOptimizationScip.hpp"
#include "pricer_Tosp.hpp"
#include "pricerTosp_BranchAndBound.hpp"
#include "vardata_tosp.hpp"
#include "BranchruleRF_Jobs.hpp"
#include "ConsHandlerRF_Job.hpp"


#include <limits>
#include <iostream>
#include <algorithm>

/**
 * Constructor.
 * Initializes SCIP, loads default plugins,
 * and creates an empty minimization problem.
 */
RunOptimizationScip::RunOptimizationScip(const InstanceTosp& inst, bool solveLPRelaxation, const std::string& outputPath)
    : instance(inst),
      bestSol_val(std::numeric_limits<int>::max()),
      bestSol_var(),
      best_LB(0),
      solveLPRelaxation(solveLPRelaxation),
      outputFilePath(outputPath)
{
    SCIP_CALL_ABORT( SCIPcreate(&scip) );
    SCIP_CALL_ABORT( SCIPincludeDefaultPlugins(scip) );

    SCIP_CALL_ABORT( SCIPcreateProbBasic(scip, "MinSetCover_TOSP") );
    SCIP_CALL_ABORT( SCIPsetObjsense(scip, SCIP_OBJSENSE_MINIMIZE) );
    SCIP_CALL_ABORT( SCIPsetIntParam(scip, "display/verblevel", 5) );

    SCIPsetIntParam(scip, "presolving/maxrounds", 0);
    SCIPsetIntParam(scip, "presolving/maxrestarts", 0);

    if (!solveLPRelaxation){
        SCIPsetObjIntegral(scip);
    }

    extractAllTools();
    extractAllJobs();
}

/**
 * Destructor.
 * Frees the SCIP environment and checks for memory leaks.
 */
RunOptimizationScip::~RunOptimizationScip() {
    if (scip != nullptr)
    {
        SCIP_CALL_ABORT( SCIPfree(&scip) );
        scip = nullptr;
    }

    BMScheckEmptyMemory();
}

/**
 * Extract tool indices (0-based).
 */
void RunOptimizationScip::extractAllTools()
{
    allToolsIndices.clear();
    for (int t = 0; t < (int)instance.n_tools; ++t)
        allToolsIndices.push_back(t);
}

/**
 * Extract job indices (0-based).
 */
void RunOptimizationScip::extractAllJobs()
{
    allJobsIndices.clear();
    for (int j = 0; j < (int)instance.n_jobs; ++j)
        allJobsIndices.push_back(j);
}

void RunOptimizationScip::getLowerBoundSweepingProcedure()
{
    using clock = std::chrono::steady_clock;
    auto t_start = clock::now();
    
    const int C = instance.capacity;

    // U = set of remaining jobs
    std::set<int> U(allJobsIndices.begin(), allJobsIndices.end());

    // G = independent set being built
    std::set<int> G;

    double LBMSW = 0;

    // Helper lambda: checks compatibility
    auto areCompatible = [&](int i, int j) -> bool {
        std::set<int> unionTools(
            instance.jobsTools[i].begin(),
            instance.jobsTools[i].end()
        );

        unionTools.insert(instance.jobsTools[j].begin(),
                          instance.jobsTools[j].end());
        return static_cast<int>(unionTools.size()) <= C;
    };

    while (!U.empty())
    {
        /* -----------------------------------------
           Compute current modified sweeping bound
           |G| + ceil(|union_{i in U} T_i| / C)
           ----------------------------------------- */
        std::set<int> residualTools;
        for (int i : U)
        {
            residualTools.insert(instance.jobsTools[i].begin(),
                                 instance.jobsTools[i].end());
        }

        double boundIteration = static_cast<double>(G.size()) + static_cast<double>(residualTools.size()) / C;
        
        LBMSW = std::max(LBMSW, boundIteration);
        /* -----------------------------------------
           Select job with fewest compatible jobs
           ----------------------------------------- */
        int selectedJob = -1;
        int minDegree   = std::numeric_limits<int>::max();

        for (int i : U)
        {
            int degree = 0;
            for (int j : U)
            {
                if (i != j && areCompatible(i, j))
                    ++degree;
            }

            if (degree < minDegree)
            {
                minDegree   = degree;
                selectedJob = i;
            }
        }

        // Add selected job to independent set
        G.insert(selectedJob);

        /* -----------------------------------------
           Remove selected job and its neighbors
           ----------------------------------------- */
        std::vector<int> toRemove;
        for (int j : U)
        {
            if (j == selectedJob || areCompatible(selectedJob, j))
                toRemove.push_back(j);
        }

        for (int j : toRemove)
            U.erase(j);
    }

    // Final independent set size is also a valid bound
    LBMSW = std::max(LBMSW, static_cast<double>(G.size()));

    auto t_end = clock::now();
    double solveTime = std::chrono::duration<double>(t_end - t_start).count();

    writeResults(
        "LB_TangDenard1988",
        "LB",
        LBMSW,
        LBMSW,
        0,  // no node exploration in LB
        solveTime
    );

    // Always print the computed bound
    std::cout << "[LBMSW] Modified Sweeping Lower Bound = "
              << LBMSW << std::endl;

    // Update best lower bound if improved
    if (LBMSW > best_LB)
    {
        best_LB = LBMSW;
        std::cout << "[LBMSW] New best lower bound found: "
                  << best_LB << std::endl;
    }
}


void RunOptimizationScip::generateCombinations(
    int offset,
    int k,
    ToolSet& current,
    std::vector<ToolSet>& result)
{
    if (k == 0) {
        result.push_back(current);
        return;
    }
    const int maxStart =
        static_cast<int>(allToolsIndices.size()) - k;

    for (int i = offset; i <= maxStart; ++i) {
        current.insert(allToolsIndices[i]);
        generateCombinations(i + 1, k - 1, current, result);
        current.erase(allToolsIndices[i]);
    }
}


void RunOptimizationScip::generateAllConfigs()
{
    allConfigs.clear();
    jobCoveringConfigs.clear();

    ToolSet current;
    generateCombinations(
        0,
        instance.capacity,
        current,
        allConfigs
    );

    /* initialize coverage map */
    for (int j : allJobsIndices)
        jobCoveringConfigs[j] = {};

    /* compute coverage */
    for (int c = 0; c < (int)allConfigs.size(); ++c)
    {
        const ToolSet& cfg = allConfigs[c];

        for (int j : allJobsIndices)
        {
            const auto& tools_j = instance.jobsTools[j];

            bool covers = true;
            for (int t : tools_j) {
                if (cfg.find(t) == cfg.end()) {
                    covers = false;
                    break;
                }
            }

            if (covers)
                jobCoveringConfigs[j].push_back(c);
        }
    }

    std::cout << "All Configs Generated: "
              << allConfigs.size()
              << " tool configurations."
              << std::endl;
}


void RunOptimizationScip::generateHeuristicConfigs()
{

    allConfigs.clear();
    jobCoveringConfigs.clear();
    double time = 0.0 ;

    /* initialize coverage map */
    for (int j : allJobsIndices){
        jobCoveringConfigs[j] = {};
    }
    // Rule to select first job of a group
    auto startRule = makeStartMaxTi(instance);
    std::cout << "=== Greedy configuration generation ===\n";

    // --- MI ---
    {
    auto score     = makeScoreMI(instance);
    auto res = buildGroupsGreedy(startRule, score, allConfigs, jobCoveringConfigs);


    heuristicResults.push_back({
        "rule_MI_ConfigGen",
        static_cast<int>(res.size()),
        time
    });
    std::cout << "MI: " << res.size() << " configurations\n";
    }

    // --- MU ---
    {
        auto score = makeScoreMU(instance);
        auto res = buildGroupsGreedy(startRule, score, allConfigs, jobCoveringConfigs);

        heuristicResults.push_back({
        "rule_MU_ConfigGen",
        static_cast<int>(res.size()),
        time
        });

        std::cout << "MU: "
                  << res.size()
                  << " configurations\n";
    }

    // --- MIMU ---
    {
        auto score = makeScoreMIMU(instance);
        auto res = buildGroupsGreedy(startRule, score, allConfigs, jobCoveringConfigs);

        heuristicResults.push_back({
        "rule_MIMU_ConfigGen",
        static_cast<int>(res.size()),
        time
        });
        
        std::cout << "MIMU: "
                  << res.size()
                  << " configurations\n";
    }

    // --- Whitney & Gaul ---
    {
        auto score = makeScoreWhitneyGaul(instance);
        auto res = buildGroupsGreedy(startRule, score, allConfigs, jobCoveringConfigs);

        heuristicResults.push_back({
        "rule_Whitney-Gaul_ConfigGen",
        static_cast<int>(res.size()),
        time
        });

        std::cout << "Whitney-Gaul: "
                  << res.size()
                  << " configurations\n";        
    }

    // --- Marginal Gain ---
    {
        auto score = makeScoreMarginal(instance, this);
        auto res = buildGroupsGreedy(startRule, score, allConfigs, jobCoveringConfigs);

        heuristicResults.push_back({
        "rule_Marginal_Gain_ConfigGen",
        static_cast<int>(res.size()),
        time
        });

        std::cout << "Marginal Gain: "
                  << res.size()
                  << " configurations\n";
    }

    // --- Rajagopalan --- 
    {
        // Start rule Rajagopalan
        auto startRule = makeScoreRajagopalan(instance);
        auto score = makeScoreRajagopalan(instance);
        auto res = buildGroupsGreedy(startRule, score, allConfigs, jobCoveringConfigs);

        heuristicResults.push_back({
        "rule_Rajagopalan_ConfigGen",
        static_cast<int>(res.size()),
        time
        });

        std::cout << "Rajagopalan: "
                  << res.size()
                  << " configurations\n";
    }

    // --- Modified Rajagopalan ---
    {
        // Start rule Modified Rajagopalan
        auto startRule = makeScoreModifiedRajagopalan(instance);
        auto score = makeScoreModifiedRajagopalan(instance);
        auto res = buildGroupsGreedy(startRule, score, allConfigs, jobCoveringConfigs);

        heuristicResults.push_back({
        "rule_Modified_Rajagopalan_ConfigGen",
        static_cast<int>(res.size()),
        time
        });

        std::cout << "Modified Rajagopalan: "
                  << res.size()
                  << " configurations\n";
    }

    std::cout << "=======================================\n";
    std::cout << "Total unique configurations generated: "
              << allConfigs.size()
              << std::endl;
}


void RunOptimizationScip::generateDietrichConfigs()
{
    // Rule to select first job of a group
    
    std::cout << "=== Dietrich configuration generation ===\n";

    for (int starting_j : allJobsIndices){
        {
        auto startRule = makeStartMaxTi(instance);
        auto score     = makeScoreDietrich(instance);
        
        auto res = buildSingleGroupGreedy(starting_j, score, allConfigs, jobCoveringConfigs);

        //std::cout << "Dietrich starting job " << starting_j << ": " << res.size() << " configurations\n";
        }
    }

    std::cout << "=======================================\n";
    std::cout << "Total unique configurations generated: "
              << allConfigs.size()
              << std::endl;
}


/**
 * Solves the Minimum Set Cover model with Heuristic.
 */
void RunOptimizationScip::solveSetCoverHeuristic()
{
    // Clear current heuristic solution
    chosenCombinations.clear();

    // Set of jobs that are not yet covered
    std::set<int> uncoveredJobs(allJobsIndices.begin(),
                                allJobsIndices.end());

    const int C = allConfigs.size();

    // Indicates whether a configuration has already been selected
    std::vector<bool> usedConfig(C, false);

    // Main greedy loop
    while (!uncoveredJobs.empty())
    {
        int bestConfig = -1;
        int bestGain   = 0;

        // Evaluate all configurations
        for (int c = 0; c < C; ++c)
        {
            if (usedConfig[c])
                continue;

            int gain = 0;

            // Count how many currently uncovered jobs
            // would be covered by configuration c
            for (int j : uncoveredJobs)
            {
                const auto& covering = jobCoveringConfigs.at(j);
                if (std::find(covering.begin(), covering.end(), c)
                    != covering.end())
                {
                    ++gain;
                }
            }

            // Select the configuration with maximum marginal coverage
            if (gain > bestGain)
            {
                bestGain   = gain;
                bestConfig = c;
            }
        }

        // No improving configuration found
        if (bestConfig == -1 || bestGain == 0)
        {
            std::cerr << "[Greedy Set Cover] No feasible cover found.\n";
            break;
        }

        // Select configuration
        usedConfig[bestConfig] = true;
        chosenCombinations.push_back(allConfigs[bestConfig]);

        // Remove newly covered jobs
        std::vector<int> toRemove;
        for (int j : uncoveredJobs)
        {
            const auto& covering = jobCoveringConfigs.at(j);
            if (std::find(covering.begin(), covering.end(), bestConfig)
                != covering.end())
            {
                toRemove.push_back(j);
            }
        }

        for (int j : toRemove)
            uncoveredJobs.erase(j);
    }

    int solValue = static_cast<int>(chosenCombinations.size());

    // Print solution
    std::cout << "[Greedy Set Cover] Solution value: "
              << solValue << "\n";

/*     std::cout << "[Greedy Set Cover] Selected configurations:\n";

    for (const auto& cfg : chosenCombinations)
        std::cout << "  - " << toolSetToString(cfg) << "\n";
 */
    // Update best solution if improved

    if (solValue < bestSol_val)
    {
        bestSol_val = solValue;
        bestSol_var = chosenCombinations;

        std::cout << "[Greedy Set Cover] New best solution found.\n";
    }
}



/**
 * Builds and solves the Minimum Set Cover model in SCIP.
 *
 * Variables:
 *   x_c = 1 if tool combination c is selected
 *
 * Constraints:
 *   Each job must be covered by at least one selected combination.
 *
 * Objective:
 *   Minimize the number of selected combinations.
 */
void RunOptimizationScip::solveExact(int timeLimitSeconds)
{
    SCIPprintVersion(scip, NULL);
    SCIP_VARTYPE vartype = solveLPRelaxation ? SCIP_VARTYPE_CONTINUOUS : SCIP_VARTYPE_BINARY;

    using clock = std::chrono::steady_clock;

    chosenCombinations.clear();

    const std::vector<ToolSet>& comboList = allConfigs;
    int C = static_cast<int>(comboList.size());

    /* ===============================
       Create decision variables
       =============================== */

    auto t_vars_start = clock::now();

    configVars.clear();
    configVars.reserve(C);

    for (int c = 0; c < C; ++c)
    {
        const ToolSet& cfg = comboList[c];
        std::string varName = "x_" + toolSetToString(cfg);

        SCIP_VAR* var = nullptr;

        SCIP_CALL_ABORT(
            SCIPcreateVarBasic(
                scip,
                &var,
                varName.c_str(),
                0.0,
                1.0,
                1.0,
                vartype
            )
        );

        // Build list of jobs covered by this configuration
        std::vector<int> jobsCovered;
        for (int j : allJobsIndices)
        {
            const auto& tools_j = instance.jobsTools[j];
            bool covers = true;
            for (int t : tools_j)
            {
                if (cfg.find(t) == cfg.end())
                {
                    covers = false;
                    break;
                }
            }
            if (covers)
                jobsCovered.push_back(j);
        }

        // Store full column structure
        // Allocate vardata
        SCIP_VARDATA* vardata = new SCIP_VARDATA();

        vardata->jobsCovered = jobsCovered;

        // Attach vardata to SCIP variable
        SCIPvarSetData(var, vardata); 
        SCIPvarSetDeltransData(var, varDelTransTosp);

        SCIP_CALL_ABORT( SCIPaddVar(scip, var) );
        SCIP_CALL_ABORT( SCIPchgVarUbLazy(scip, var, 1.0) );

        // Store only for bookkeeping if you still want
        configVars.push_back({ cfg, jobsCovered, var });

        SCIP_CALL_ABORT( SCIPreleaseVar(scip, &var) );
    }

    auto t_vars_end = clock::now();
    std::cout << "[TIME] Variable creation: "
              << std::chrono::duration<double>(t_vars_end - t_vars_start).count()
              << " s\n";

    /* ===============================
       Add coverage constraints
       =============================== */

    auto t_cons_start = clock::now();

    jobCoverConss.clear();
    jobCoverConss.resize(instance.n_jobs, nullptr);

    for (int j : allJobsIndices)
    {
        char con_name[255];
        SCIPsnprintf(con_name, 255, "cover_job_%d", j);

        // HERE
        if(jobCoveringConfigs.find(j) == jobCoveringConfigs.end())
        {
            std::cout << "Missing job in jobCoveringConfigs: " << j << std::endl;
        }
        // HERE

        const auto& coveringConfigs = jobCoveringConfigs.at(j);

        std::vector<SCIP_VAR*> vars;
        std::vector<SCIP_Real> vals;

        for (int c : coveringConfigs)
        {
            vars.push_back(configVars[c].var_ptr);
            vals.push_back(1.0);
        }

        SCIP_CONS* cons = nullptr;

        SCIP_CALL_ABORT(
            SCIPcreateConsLinear(
                scip,
                &cons,
                con_name,
                (int)vars.size(),
                vars.data(),
                vals.data(),
                1.0,
                SCIPinfinity(scip),
                TRUE, FALSE, TRUE, TRUE, TRUE,
                FALSE, TRUE, FALSE, FALSE, FALSE
            )
        );
        // Add new variables in pricing
        SCIP_CALL_ABORT( SCIPsetConsModifiable(scip, cons, TRUE) );

        SCIP_CALL_ABORT( SCIPaddCons(scip, cons) );
        jobCoverConss[j] = cons;
    }

    auto t_cons_end = clock::now();
    std::cout << "[TIME] Constraint creation: "
              << std::chrono::duration<double>(t_cons_end - t_cons_start).count()
              << " s\n";

    ////////////////////////////////////////////////////////////
    // Include Adapted pluggins
    ////////////////////////////////////////////////////////////
        
    /* ===============================
    Pricer
    =============================== */

    ObjPricerTosp* pricer = new ObjPricerTosp(
        scip,
        "TOSP_Pricer",
        &instance,
        this
    );

    SCIP_CALL_ABORT(
        SCIPincludeObjPricer(
            scip,
            pricer,
            TRUE
        )
    );

    SCIP_CALL_ABORT(
        SCIPactivatePricer(
            scip,
            SCIPfindPricer(scip, "TOSP_Pricer")
        )
    );
    
    /* ===============================
    Constraint Handler
    =============================== */
    ConshdlrSamediff* conshdlr = new ConshdlrSamediff(scip);
    SCIP_CALL_ABORT( SCIPincludeObjConshdlr(scip, conshdlr, TRUE) );

    /* ===============================
    Branching Rule
    =============================== */
    BranchruleRF_Jobs* branchrule = new BranchruleRF_Jobs( scip, this);
    SCIP_CALL_ABORT(
        SCIPincludeObjBranchrule(
            scip,
            branchrule,
            TRUE
        )
    );

    /* ===============================
       Solve
       =============================== */
    SCIP_CALL_ABORT( SCIPsetRealParam(scip, "limits/time", (SCIP_Real) timeLimitSeconds) );
    auto t_start = clock::now();
    SCIP_CALL_ABORT( SCIPsolve(scip) );
    auto t_end = clock::now();
    /* ===============================
       Retrieve solution
       =============================== */

    // Function to check Ryan-Foster branching rule
    // computePromisingPairsFromLP();

    SCIP_SOL* sol = SCIPgetBestSol(scip);

    double bestUP = -1.0;
    if(sol)
        bestUP = SCIPgetSolOrigObj(scip, sol);

    double lowerBound = SCIPgetDualbound(scip);

    double solveTime =
        std::chrono::duration<double>(t_end - t_start).count();

    std::string type = solveLPRelaxation ? "LP" : "MIP";

    /* --- write results --- */
    int nodes = static_cast<int>(SCIPgetNNodes(scip));
    writeResults(
        "CG_Crama1994",
        type,
        bestUP,
        lowerBound,
        nodes,
        solveTime
    );

    if (!sol)
    {
        std::cout << "[SCIP] No feasible solution found.\n";
        return;
    }

    chosenCombinations.clear();

    for (const auto& cvar : configVars)
    {
        if (SCIPgetSolVal(scip, sol, cvar.var_ptr) > 0.5)
            chosenCombinations.push_back(cvar.config);
    }

    int solValue = static_cast<int>(chosenCombinations.size());

    std::cout << "[SCIP Set Cover] Optimal solution value: "
              << solValue << "\n";
    /* ===============================
       Cleanup
       =============================== */

    for (SCIP_CONS*& cons : jobCoverConss)
        if (cons != nullptr)
            SCIP_CALL_ABORT( SCIPreleaseCons(scip, &cons) );

}


#include <fstream>
#include <iomanip>


void RunOptimizationScip::writeResults(
    const std::string& modelName,
    const std::string& modelType, // LB UP or BOTH
    double bestUP,
    double lowerBound,
    int nodes,
    double solveTime
)
{
    if(outputFilePath.empty())
        return;

    std::ofstream file(outputFilePath, std::ios::app);

    if(!file.is_open())
    {
        std::cerr << "Error opening results file.\n";
        return;
    }

    file << std::fixed << std::setprecision(6);

    double gap = 0.0;
    if(bestUP > 0.0)
        gap = std::abs(bestUP - lowerBound) / std::abs(bestUP);

    file << modelName << " | "
         << modelType << " | "
         << bestUP << " | "
         << lowerBound << " | "
         << gap * 100.0 << " | "
         << nodes << " | "
         << solveTime << "\n";

    file.close();
}

void RunOptimizationScip::computePromisingPairsFromLP()
{
    std::cout << "\n=== Computing Promising Ryan-Foster Pairs (LP) ===\n";

    int nJobs = instance.n_jobs;

    // Get current LP solution
    SCIP_SOL* sol = SCIPgetBestSol(scip);

    if (sol == nullptr)
    {
        std::cout << "No solution available.\n";
        return;
    }

    // Upper-triangular matrix w_ij
    std::vector<std::vector<double>> pairWeight(
        nJobs,
        std::vector<double>(nJobs, 0.0)
    );

    int nvars = SCIPgetNVars(scip);
    std::cout << "\n--- Columns in SCIP : " << nvars << "\n";
    std::cout << "\n--- Columns saved : " << configVars.size() << "\n";
    
    std::cout << "\n--- LP Columns (x_c > 0) ---\n";

    for (const auto& cvar : configVars)
    {
        if (cvar.var_ptr == nullptr)
            continue;

        double val = SCIPgetSolVal(scip, sol, cvar.var_ptr);

        if (val <= 1e-9)
            continue;

        // Print column
        std::cout << "Variable: "
                  << SCIPvarGetName(cvar.var_ptr) << "\n";

        std::cout << "  Covers jobs: { ";
        for (int j : cvar.jobsCovered)
            std::cout << j << " ";
        std::cout << "}  value = " << val << "\n";

        //  jobs Covered
        const std::vector<int>& jobList = cvar.jobsCovered;

        for (size_t i = 0; i < jobList.size(); ++i)
        {
            for (size_t j = i + 1; j < jobList.size(); ++j)
            {
                int a = jobList[i];
                int b = jobList[j];

                if (a > b)
                    std::swap(a, b);

                pairWeight[a][b] += val;
            }
        }
    }

    struct PairInfo
    {
        int i;
        int j;
        double weight;
        double score;
    };

    std::vector<PairInfo> candidates;

    for (int i = 0; i < nJobs; ++i)
    {
        for (int j = i + 1; j < nJobs; ++j)
        {
            double w = pairWeight[i][j];

            if (w > 1e-9 && w < 1.0 - 1e-9)
            {
                double score = std::min(w, 1.0 - w);
                candidates.push_back({ i, j, w, score });
            }
        }
    }

    std::sort(candidates.begin(), candidates.end(),
              [](const PairInfo& a, const PairInfo& b)
              {
                  return a.score > b.score;
              });

    if (candidates.empty())
    {
        std::cout << "\nNo fractional pairs found.\n";
        return;
    }

    std::cout << "\n--- Top Promising Pairs ---\n";

    int limit = std::min((int)candidates.size(), 10);

    for (int k = 0; k < limit; ++k)
    {
        const auto& p = candidates[k];

        std::cout << "Pair (" << p.i << ", " << p.j << ")"
                  << "  w_ij = " << p.weight
                  << "  score = " << p.score << "\n";
    }

    std::cout << "==============================================\n";
}


void RunOptimizationScip::writeBestHeuristic()
{
    if(heuristicResults.empty())
        return;

    int bestUB = std::numeric_limits<int>::max();
    std::string bestName;
    double bestTime = 0.0;

    for(const auto& h : heuristicResults)
    {
        if(h.upperBound < bestUB)
        {
            bestUB = h.upperBound;
            bestName = h.name;
            bestTime = h.time;
        }
    }

    // Usar writeResults existente
    writeResults(
        bestName,
        "UP",
        bestUB,
        bestUB,          // LB = UB para heurística
        0,               // nodes = 0 no node exploration in heuristic
        bestTime
    );
}


