#include "RunOptimizationJansCplex.hpp"
#include <iostream>
#include <chrono>
#include <algorithm>

ILOSTLBEGIN

RunOptimizationJansCplex::RunOptimizationJansCplex(
    const InstanceTosp& inst,
    bool solveLPRelaxation,
    const std::string& outputPath
)
    : RunOptimizationJans(inst, solveLPRelaxation, outputPath)
{
}

RunOptimizationJansCplex::~RunOptimizationJansCplex()
{
}

void RunOptimizationJansCplex::solveExact(int timeLimitSeconds)
{
    using clock = std::chrono::steady_clock;

    const int n = instance.n_jobs;
    const int m = instance.n_tools;
    const int C = instance.capacity;

    /* ===============================
       Job ordering (High → Low)
       =============================== */

    std::vector<int> jobOrder(n);
    for(int i = 0; i < n; ++i)
        jobOrder[i] = i;

    std::sort(jobOrder.begin(), jobOrder.end(),
        [&](int a, int b)
        {
            return instance.jobsTools[a].size() >
                   instance.jobsTools[b].size();
        });

    IloEnv env;

    try
    {
        IloModel model(env);

        /* ===============================
           Variables
           =============================== */

        std::vector<std::vector<IloNumVar>> v(n);

        for(int i = 0; i < n; ++i)
        {
            v[i].resize(i+1);

            for(int h = 0; h <= i; ++h)
            {
                if(solveLPRelaxation)
                    v[i][h] = IloNumVar(env,0,1,ILOFLOAT);
                else
                    v[i][h] = IloNumVar(env,0,1,ILOBOOL);

                v[i][h].setName(
                    ("v_" + std::to_string(i) + "_" + std::to_string(h)).c_str()
                );

                model.add(v[i][h]);
            }
        }

        std::vector<std::vector<IloNumVar>> y(
            m,
            std::vector<IloNumVar>(n)
        );

        for(int l = 0; l < m; ++l)
        {
            for(int h = 0; h < n; ++h)
            {
                if(solveLPRelaxation)
                    y[l][h] = IloNumVar(env,0,1,ILOFLOAT);
                else
                    y[l][h] = IloNumVar(env,0,1,ILOBOOL);

                y[l][h].setName(
                    ("y_" + std::to_string(l) + "_" + std::to_string(h)).c_str()
                );

                model.add(y[l][h]);
            }
        }

        /* ===============================
           Objective
           =============================== */

        IloExpr obj(env);

        for(int h = 0; h < n; ++h)
            obj += v[h][h];

        model.add(IloMinimize(env,obj));
        obj.end();

        /* ===============================
           Constraints
           =============================== */

        /* ---- (1) Assignment ---- */

        for(int i = 0; i < n; ++i)
        {
            IloExpr expr(env);

            for(int h = 0; h <= i; ++h)
                expr += v[i][h];

            model.add(expr == 1);

            expr.end();
        }

        /* ---- (2) Cluster activation: v[i][h] ≤ v[h][h] ---- */

        for(int i = 0; i < n; ++i)
        {
            for(int h = 0; h < i; ++h)
            {
                model.add(v[i][h] - v[h][h] <= 0);
            }
        }

        /* ---- (3) Tool linking ---- */

        for(int i = 0; i < n; ++i)
        {
            int job_i = jobOrder[i];

            for(int h = 0; h <= i; ++h)
            {
                for(int l : instance.jobsTools[job_i])
                {
                    model.add(v[i][h] - y[l][h] <= 0);
                }
            }
        }

        /* ---- (4) Capacity ---- */

        for(int h = 0; h < n; ++h)
        {
            IloExpr expr(env);

            for(int l = 0; l < m; ++l)
                expr += y[l][h];

            expr -= C * v[h][h];

            model.add(expr <= 0);

            expr.end();
        }

        /* ===============================
           Solve
           =============================== */

        IloCplex cplex(model);

        cplex.setOut(std::cout);
        cplex.setParam(IloCplex::Param::TimeLimit,timeLimitSeconds);

        auto t_start = clock::now();

        bool solved = cplex.solve();

        auto t_end = clock::now();

        double bestUP = -1;
        double lowerBound = -1;
        int nodes = -1;

        if(solved)
        {
            bestUP = cplex.getObjValue();
            lowerBound = cplex.getBestObjValue();
            nodes = cplex.getNnodes();
        }

        double solveTime =
            std::chrono::duration<double>(t_end - t_start).count();

        std::string type = solveLPRelaxation ? "LP" : "MIP";

        writeResults(
            "ARF Jans (CPLEX)",
            type,
            bestUP,
            lowerBound,
            nodes,
            solveTime
        );

        if(solved)
        {
            std::cout << "[ARF Jans][CPLEX] Optimal value: "
                      << bestUP << "\n";
        }
        else
        {
            std::cout << "No solution found.\n";
        }

        std::cout << "Time: " << solveTime << " s\n";

        env.end();
    }
    catch(IloException& e)
    {
        std::cerr << "CPLEX Error: " << e << "\n";
        env.end();
    }
}