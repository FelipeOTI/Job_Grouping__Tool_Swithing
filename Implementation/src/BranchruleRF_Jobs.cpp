#include "BranchruleRF_Jobs.hpp"
#include "ConsHandlerRF_Job.hpp"  
#include "vardata_tosp.hpp"

#include <iostream>

//#define BRANCH_DEBUG
//#define VALIDATOR_BRANCH_RULE

void BranchruleRF_Jobs::validateBranchingConstraintsLP(SCIP* scip)
{
#ifdef VALIDATOR_BRANCH_RULE

    int nJobs = _master->instance.n_jobs;

    std::vector<std::vector<double>> pairWeight(
        nJobs,
        std::vector<double>(nJobs, 0.0)
    );

    SCIP_VAR** vars = SCIPgetVars(scip);
    int nvars = SCIPgetNVars(scip);

    // --- Recompute pair weights from LP solution ---
    for(int v = 0; v < nvars; ++v)
    {
        SCIP_VAR* var = vars[v];

        double solval = SCIPgetVarSol(scip, var);

        if(SCIPisZero(scip, solval))
            continue;

        SCIP_VARDATA* vardata =
            (SCIP_VARDATA*) SCIPvarGetData(var);

        if(vardata == nullptr)
            continue;

        const std::vector<int>& jobs = vardata->jobsCovered;

        for(size_t i = 0; i < jobs.size(); ++i)
        {
            for(size_t j = i+1; j < jobs.size(); ++j)
            {
                int a = jobs[i];
                int b = jobs[j];

                if(a > b) std::swap(a,b);

                pairWeight[a][b] += solval;
            }
        }
    }

    // --- Check branching constraints ---
    SCIP_CONSHDLR* samediff_hdlr =
        SCIPfindConshdlr(scip,"samediff");

    SCIP_CONS** conss =
        SCIPconshdlrGetConss(samediff_hdlr);

    int nconss =
        SCIPconshdlrGetNConss(samediff_hdlr);

    for(int c = 0; c < nconss; ++c)
    {
        if(!SCIPconsIsActive(conss[c]))
            continue;

        SCIP_ConsData* consdata =
            (SCIP_ConsData*) SCIPconsGetData(conss[c]);


        int i = consdata->job1;
        int j = consdata->job2;
        bool same = consdata->same;

        if(i > j) std::swap(i,j);

        double w = pairWeight[i][j];

        if(same)
        {
            if(!SCIPisFeasEQ(scip, w, 1.0))
            {
                std::cout << "[ERROR] SAME constraint violated ("
                          << i << "," << j << ") "
                          << "w=" << w << "\n";
            }
        }
        else
        {
            if(!SCIPisFeasZero(scip, w))
            {
                std::cout << "[ERROR] DIFFER constraint violated ("
                          << i << "," << j << ") "
                          << "w=" << w << "\n";
            }
        }
    }

#endif
}

SCIP_DECL_BRANCHEXECLP(BranchruleRF_Jobs::scip_execlp)
{
    #ifdef BRANCH_DEBUG
    std::cout << "\n==============================\n";
    std::cout << "[BRANCHRULE] EXEC LP\n";
    std::cout << " Node: "
            << SCIPnodeGetNumber(SCIPgetCurrentNode(scip))
            << "\n";
    std::cout << " Depth: "
            << SCIPgetDepth(scip)
            << "\n" <<
            "LP value = "
              << SCIPgetLPObjval(scip)
              << "\n";
    #endif

    #ifdef VALIDATOR_BRANCH_RULE
    validateBranchingConstraintsLP(scip);
    #endif
    
    *result = SCIP_DIDNOTRUN;

    SCIP_VAR** lpcands = nullptr;
    SCIP_Real* lpcandsfrac = nullptr;
    int nlpcands = 0;

    SCIP_CALL(
        SCIPgetLPBranchCands(
            scip,
            &lpcands,
            nullptr,
            &lpcandsfrac,
            nullptr,
            &nlpcands,
            nullptr
        )
    );

    if(nlpcands == 0)
        return SCIP_OKAY;

    int nJobs = _master->instance.n_jobs;

    std::vector<std::vector<double>> pairWeight(
        nJobs,
        std::vector<double>(nJobs, 0.0)
    );

    // === Compute w_ij correctly ===
    for(int v = 0; v < nlpcands; ++v)
    {
        SCIP_VAR* var = lpcands[v];

        double solval = SCIPgetVarSol(scip, var);

        if(SCIPisZero(scip, solval))
            continue;

        SCIP_VARDATA* vardata =
            (SCIP_VARDATA*) SCIPvarGetData(var);

        if(vardata == nullptr)
            continue;

        const std::vector<int>& jobs =
            vardata->jobsCovered;

        for(size_t i = 0; i < jobs.size(); ++i)
        {
            for(size_t j = i+1; j < jobs.size(); ++j)
            {
                int a = jobs[i];
                int b = jobs[j];

                if(a > b) std::swap(a,b);

                pairWeight[a][b] += solval;
            }
        }
    }

    // === Select best pair ===
    int best_i = -1;
    int best_j = -1;
    double bestScore = 0.0;

    for(int i = 0; i < nJobs; ++i)
    {
        for(int j = i+1; j < nJobs; ++j)
        {
            double w = pairWeight[i][j];

            if(SCIPisFeasGT(scip, w, 0.0) &&
               SCIPisFeasLT(scip, w, 1.0))
            {
                double score = std::min(w, 1.0 - w);

                if(score > bestScore)
                {
                    bestScore = score;
                    best_i = i;
                    best_j = j;
                }
            }
        }
    }

    #ifdef BRANCH_DEBUG
    if(best_i != -1)
    {
        std::cout << "[BRANCHRULE] Selected pair: ("
                << best_i << ", "
                << best_j << ")\n";
    }
    #endif

    if(best_i == -1)
        return SCIP_OKAY;

    SCIP_NODE* childSame;
    SCIP_NODE* childDiffer;

    SCIP_CALL(
        SCIPcreateChild(
            scip,
            &childSame,
            0.0,
            SCIPgetLocalTransEstimate(scip)
        )
    );

    SCIP_CALL(
        SCIPcreateChild(
            scip,
            &childDiffer,
            0.0,
            SCIPgetLocalTransEstimate(scip)
        )
    );

    // SAME
    {
        SCIP_CONS* cons = nullptr;

        SCIP_CALL(
            SCIPcreateConsSamediffTosp(
                scip,
                &cons,
                "same",
                best_i,
                best_j,
                TRUE
            )
        );

        SCIP_CALL(
            SCIPaddConsNode(scip, childSame, cons, nullptr)
        );

        SCIP_CALL( SCIPreleaseCons(scip, &cons) );
    }

    // DIFFER
    {
        SCIP_CONS* cons = nullptr;

        SCIP_CALL(
            SCIPcreateConsSamediffTosp(
                scip,
                &cons,
                "differ",
                best_i,
                best_j,
                FALSE
            )
        );

        SCIP_CALL(
            SCIPaddConsNode(scip, childDiffer, cons, nullptr)
        );

        SCIP_CALL( SCIPreleaseCons(scip, &cons) );
    }

    *result = SCIP_BRANCHED;

    return SCIP_OKAY;
}