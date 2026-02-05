#include "RunOptimizationScip.hpp"
#include <iostream>
#include <algorithm>

/**
 * Constructor.
 * Initializes SCIP, loads default plugins,
 * and creates an empty minimization problem.
 */
RunOptimizationScip::RunOptimizationScip(const InstanceTosp& inst)
    : instance(inst)
{
    SCIP_CALL_ABORT( SCIPcreate(&scip) );
    SCIP_CALL_ABORT( SCIPincludeDefaultPlugins(scip) );
    SCIP_CALL_ABORT( SCIPcreateProbBasic(scip, "MinSetCover_TOSP") );
    SCIP_CALL_ABORT( SCIPsetObjsense(scip, SCIP_OBJSENSE_MINIMIZE) );
    SCIP_CALL_ABORT( SCIPsetIntParam(scip, "display/verblevel", 5) );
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
    extractAllTools();
    extractAllJobs();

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
    extractAllTools();
    extractAllJobs();

    allConfigs.clear();
    jobCoveringConfigs.clear();

    /* initialize coverage map */
    for (int j : allJobsIndices)
        jobCoveringConfigs[j] = {};

    std::cout << "=== Greedy configuration generation ===\n";

    // --- MI ---
    {
        auto score = makeScoreMI(instance);
        auto res = buildGroupsGreedy(score, allConfigs, jobCoveringConfigs);

        std::cout << "MI: "
                  << res.size()
                  << " configurations\n";
    }

    // --- MU ---
    {
        auto score = makeScoreMU(instance);
        auto res = buildGroupsGreedy(score, allConfigs, jobCoveringConfigs);

        std::cout << "MU: "
                  << res.size()
                  << " configurations\n";
    }

    // --- MIMU ---
    {
        auto score = makeScoreMIMU(instance);
        auto res = buildGroupsGreedy(score, allConfigs, jobCoveringConfigs);

        std::cout << "MIMU: "
                  << res.size()
                  << " configurations\n";
    }

    // --- Whitney & Gaul ---
    {
        auto score = makeScoreWhitneyGaul(instance);
        auto res = buildGroupsGreedy(score, allConfigs, jobCoveringConfigs);

        std::cout << "Whitney-Gaul: "
                  << res.size()
                  << " configurations\n";        
    }

    // --- Marginal Gain ---
    {
        auto score = makeScoreMarginal(instance, this);
        
        auto res = buildGroupsGreedy(score, allConfigs, jobCoveringConfigs);

        std::cout << "Marginal Gain: "
                  << res.size()
                  << " configurations\n";
    }

    // --- Rajagopalan ---
    {
        auto score = makeScoreRajagopalan(instance);
        auto res = buildGroupsGreedy(score, allConfigs, jobCoveringConfigs);

        std::cout << "Rajagopalan: "
                  << res.size()
                  << " configurations\n";
    }

    // --- Modified Rajagopalan ---
    {
        auto score = makeScoreModifiedRajagopalan(instance);
        auto res = buildGroupsGreedy(score, allConfigs, jobCoveringConfigs);

        std::cout << "Modified Rajagopalan: "
                  << res.size()
                  << " configurations\n";
    }

    std::cout << "=======================================\n";
    std::cout << "Total unique configurations generated: "
              << allConfigs.size()
              << std::endl;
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
void RunOptimizationScip::solveSetCover() {
    SCIPprintVersion(scip, NULL);

    using clock = std::chrono::steady_clock;

    auto t_start_total = clock::now();

    chosenCombinations.clear();

    const std::vector<ToolSet>& comboList = allConfigs;
    int C = comboList.size();

    /* ===============================
       Create binary decision variables
       =============================== */
    auto t_vars_start = clock::now();

    std::vector<SCIP_VAR*> x(C, (SCIP_VAR*) NULL);
    for (int c = 0; c < C; ++c) {
        const ToolSet& config = comboList[c];
        std::string varName = "x_" + toolSetToString(config);

        SCIP_CALL_ABORT(
            SCIPcreateVar(
                scip,
                &x[c],
                varName.c_str(),
                0.0,
                1.0,
                1.0,
                SCIP_VARTYPE_BINARY,
                TRUE,
                FALSE,
                NULL,
                NULL,
                NULL,
                NULL,
                NULL
            )
        );
        SCIP_CALL_ABORT( SCIPaddVar(scip, x[c]) );
    }

    auto t_vars_end = clock::now();
    std::cout << "[TIME] Variable creation: "
              << std::chrono::duration<double>(t_vars_end - t_vars_start).count()
              << " s" << std::endl;

    /* ===============================
       Add coverage constraints
       =============================== */
    auto t_cons_start = clock::now();

    std::vector<SCIP_CONS*> cover_job_cons(allJobsIndices.size(), (SCIP_CONS*)NULL);

    for (int j : allJobsIndices)
    {
        char con_name[255];
        SCIPsnprintf(con_name, 255, "cover_job_%d", j);

        const auto& coveringConfigs = jobCoveringConfigs.at(j);

        std::vector<SCIP_VAR*> vars;
        std::vector<SCIP_Real> vals;

        for (int c : coveringConfigs)
        {
            vars.push_back(x[c]);
            vals.push_back(1.0);
        }

        SCIP_CONS* cons;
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
                TRUE,
                FALSE,
                TRUE,
                TRUE,
                TRUE,
                FALSE,
                FALSE,
                FALSE,
                FALSE,
                FALSE
            )
        );

        SCIP_CALL_ABORT( SCIPaddCons(scip, cons) );
        cover_job_cons[j ] = cons;
    }

    auto t_cons_end = clock::now();
    std::cout << "[TIME] Constraint creation: "
              << std::chrono::duration<double>(t_cons_end - t_cons_start).count()
              << " s" << std::endl;

    auto t_model_end = clock::now();
    std::cout << "[TIME] Model building (total): "
              << std::chrono::duration<double>(t_model_end - t_start_total).count()
              << " s" << std::endl;

    /* ===============================
       Solve the model
       =============================== */
    auto t_solve_start = clock::now();

    SCIP_CALL_ABORT( SCIPsolve(scip) );

    auto t_solve_end = clock::now();
    std::cout << "[TIME] SCIP solve: "
              << std::chrono::duration<double>(t_solve_end - t_solve_start).count()
              << " s" << std::endl;

    /* ===============================
       Retrieve solution
       =============================== */
    SCIP_SOL* sol = SCIPgetBestSol(scip);
    if (!sol) {
        std::cout << "No feasible solution found." << std::endl;
        return;
    }

    for (int c = 0; c < C; ++c) {
        if (SCIPgetSolVal(scip, sol, x[c]) > 0.5)
            chosenCombinations.push_back(comboList[c]);
    }

    std::cout << "SCIP Min Set Cover solution uses "
              << chosenCombinations.size()
              << " tool combinations." << std::endl;

    /* ===============================
       Release constraints and variables
       =============================== */
    for (SCIP_CONS* cons : cover_job_cons)
        if (cons != nullptr)
            SCIP_CALL_ABORT( SCIPreleaseCons(scip, &cons) );

    for (SCIP_VAR* var : x)
        if (var != nullptr)
            SCIP_CALL_ABORT( SCIPreleaseVar(scip, &var) );
}

