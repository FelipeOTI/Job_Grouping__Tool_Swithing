#include "RunOptimizationJans.hpp"
#include <iostream>
#include <vector>
#include <chrono>

RunOptimizationJans::RunOptimizationJans(const InstanceTosp& inst, bool solveLPRelaxation, const std::string& outputPath)
    : RunOptimizationScip(inst, solveLPRelaxation, outputPath)
{
    // Change problem name (optional)
    SCIPfreeProb(scip);
    SCIPcreateProbBasic(scip, "JGP_ARF_Jans2013");
    SCIPsetIntParam(scip, "presolving/maxrounds", 0);
    SCIPsetIntParam(scip, "presolving/maxrestarts", 0);
}

RunOptimizationJans::~RunOptimizationJans()
{
    // Base destructor handles SCIPfree
}

void RunOptimizationJans::solveExact(int timeLimitSeconds)
{
    SCIPprintVersion(scip, NULL);
    SCIP_VARTYPE vartype = solveLPRelaxation ? SCIP_VARTYPE_CONTINUOUS : SCIP_VARTYPE_BINARY;

    using clock = std::chrono::steady_clock;

    const int n = instance.n_jobs;
    const int m = instance.n_tools;
    const int C = instance.capacity;

    /* ===============================
       Applying ordering High to Low
       =============================== */
    std::vector<int> jobOrder(n);
    for(int i = 0; i < n; ++i)
        jobOrder[i] = i;

    // sort jobs by decreasing number of tools
    std::sort(jobOrder.begin(), jobOrder.end(),
        [&](int a, int b)
        {
            return instance.jobsTools[a].size() > instance.jobsTools[b].size();
        });

    /* ===============================
       Variables
       =============================== */

    // v[i][h] only for h <= i
    std::vector<std::vector<SCIP_VAR*>> v(n);
    for(int i = 0; i < n; ++i)
        v[i].resize(i + 1, nullptr);

    // y[l][h]
    std::vector<std::vector<SCIP_VAR*>> y(m,
        std::vector<SCIP_VAR*>(n, nullptr));

    /* ---- Create v variables ---- */
    for(int i = 0; i < n; ++i)
    {
        for(int h = 0; h <= i; ++h)
        {
            std::string name = "v_" + std::to_string(i) + "_" + std::to_string(h);

            SCIP_CALL_ABORT(
                SCIPcreateVar(
                    scip,
                    &v[i][h],
                    name.c_str(),
                    0.0, 1.0,
                    (i == h) ? 1.0 : 0.0,   // objective only for v[h][h]
                    vartype,
                    TRUE, FALSE,
                    NULL,NULL,NULL,NULL,NULL
                )
            );

            SCIP_CALL_ABORT( SCIPaddVar(scip, v[i][h]) );
        }
    }

    /* ---- Create y variables ---- */
    for(int l = 0; l < m; ++l)
    {
        for(int h = 0; h < n; ++h)
        {
            std::string name = "y_" + std::to_string(l) + "_" + std::to_string(h);

            SCIP_CALL_ABORT(
                SCIPcreateVar(
                    scip,
                    &y[l][h],
                    name.c_str(),
                    0.0, 1.0,
                    0.0,
                    vartype,
                    TRUE, FALSE,
                    NULL,NULL,NULL,NULL,NULL
                )
            );

            SCIP_CALL_ABORT( SCIPaddVar(scip, y[l][h]) );
        }
    }

    /* ===============================
       Constraints
       =============================== */

    /* ---- (1) Assignment constraints ---- */
    for(int i = 0; i < n; ++i)
    {
        SCIP_CONS* cons = nullptr;
        std::string name = "assign_" + std::to_string(i);

        std::vector<SCIP_VAR*> vars;
        std::vector<SCIP_Real> vals;

        for(int h = 0; h <= i; ++h)
        {
            vars.push_back(v[i][h]);
            vals.push_back(1.0);
        }

        SCIP_CALL_ABORT(
            SCIPcreateConsLinear(
                scip, &cons, name.c_str(),
                vars.size(), vars.data(), vals.data(),
                1.0, 1.0,
                TRUE,FALSE,TRUE,TRUE,TRUE,
                FALSE,TRUE,FALSE,FALSE,FALSE
            )
        );

        SCIP_CALL_ABORT( SCIPaddCons(scip, cons) );
        SCIPreleaseCons(scip, &cons);
    }

    /* ---- (2) Linking v[i][h] <= v[h][h] ---- */
    for(int i = 0; i < n; ++i)
    {
        for(int h = 0; h < i; ++h)
        {
            SCIP_CONS* cons = nullptr;
            std::string name = "link_cluster_" +
                               std::to_string(i) + "_" +
                               std::to_string(h);

            SCIP_VAR* vars[2] = { v[i][h], v[h][h] };
            SCIP_Real vals[2] = { 1.0, -1.0 };

            SCIP_CALL_ABORT(
                SCIPcreateConsLinear(
                    scip, &cons, name.c_str(),
                    2, vars, vals,
                    -SCIPinfinity(scip), 0.0,
                    TRUE,FALSE,TRUE,TRUE,TRUE,
                    FALSE,TRUE,FALSE,FALSE,FALSE
                )
            );

            SCIP_CALL_ABORT( SCIPaddCons(scip, cons) );
            SCIPreleaseCons(scip, &cons);
        }
    }

    /* ---- (3) Tool linking v[i][h] <= y[l][h] ---- */
    for(int i = 0; i < n; ++i)
    {
        int job_i = jobOrder[i];

        for(int h = 0; h <= i; ++h)
        {
            for(int l : instance.jobsTools[job_i])
            {
                SCIP_CONS* cons = nullptr;

                std::string name =
                    "tool_link_" +
                    std::to_string(i) + "_" +
                    std::to_string(h) + "_" +
                    std::to_string(l);

                SCIP_VAR* vars[2] = { v[i][h], y[l][h] };
                SCIP_Real vals[2] = { 1.0, -1.0 };

                SCIP_CALL_ABORT(
                    SCIPcreateConsLinear(
                        scip, &cons, name.c_str(),
                        2, vars, vals,
                        -SCIPinfinity(scip), 0.0,
                        TRUE,FALSE,TRUE,TRUE,TRUE,
                        FALSE,TRUE,FALSE,FALSE,FALSE
                    )
                );

                SCIP_CALL_ABORT(SCIPaddCons(scip, cons));
                SCIPreleaseCons(scip, &cons);
            }
        }
    }

    /* ---- (4) Capacity constraints ---- */
    for(int h = 0; h < n; ++h)
    {
        SCIP_CONS* cons = nullptr;
        std::string name = "capacity_" + std::to_string(h);

        std::vector<SCIP_VAR*> vars;
        std::vector<SCIP_Real> vals;

        for(int l = 0; l < m; ++l)
        {
            vars.push_back(y[l][h]);
            vals.push_back(1.0);
        }

        vars.push_back(v[h][h]);
        vals.push_back(-C);

        SCIP_CALL_ABORT(
            SCIPcreateConsLinear(
                scip, &cons, name.c_str(),
                vars.size(), vars.data(), vals.data(),
                -SCIPinfinity(scip), 0.0,
                TRUE,FALSE,TRUE,TRUE,TRUE,
                FALSE,TRUE,FALSE,FALSE,FALSE
            )
        );

        SCIP_CALL_ABORT( SCIPaddCons(scip, cons) );
        SCIPreleaseCons(scip, &cons);
    }

    /* ===============================
       Solve
       =============================== */
    SCIP_CALL_ABORT( SCIPsetRealParam(scip, "limits/time", (SCIP_Real) timeLimitSeconds) );
    auto t_start = clock::now();
    SCIP_CALL_ABORT( SCIPsolve(scip) );
    auto t_end = clock::now();

    SCIP_SOL* sol = SCIPgetBestSol(scip);

    double bestUP = -1.0;
    if(sol)
        bestUP = SCIPgetSolOrigObj(scip, sol);

    double lowerBound = SCIPgetDualbound(scip);

    double solveTime =
        std::chrono::duration<double>(t_end - t_start).count();

    /* --- write results --- */
    std::string type = solveLPRelaxation ? "LP" : "MIP";
    int nodes = static_cast<int>(SCIPgetNNodes(scip));
    writeResults(
        "ARF- Jans (SCIP)",
        type,
        bestUP,
        lowerBound,
        nodes,
        solveTime
    );

    if(sol)
    {
        double obj = SCIPgetSolOrigObj(scip, sol);
        std::cout << "[ARF Jans][SCIP] Optimal value: "
                  << obj << "\n";
    }
    else
    {
        std::cout << "No solution found.\n";
    }

    std::cout << "Time: "
              << std::chrono::duration<double>(t_end - t_start).count()
              << " s\n";

    // ====================================

    for(int i = 0; i < n; ++i)
    {
        for(int h = 0; h <= i; ++h)
        {
            if(v[i][h] != nullptr)
                SCIP_CALL_ABORT( SCIPreleaseVar(scip, &v[i][h]) );
        }
    }

    // release y variables
    for(int l = 0; l < m; ++l)
    {
        for(int h = 0; h < n; ++h)
        {
            if(y[l][h] != nullptr)
                SCIP_CALL_ABORT( SCIPreleaseVar(scip, &y[l][h]) );
        }
    }
}