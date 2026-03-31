#include "pricerTosp_BranchAndBound.hpp"
#include "RunOptimizationScip.hpp"

#include <iomanip>

// #define IPDEBUG

Pricer_BranchAndBound::Pricer_BranchAndBound(
    SCIP* scip,
    const char* name,
    const InstanceTosp* instance,
    RunOptimizationScip* master
)
: ObjPricerTosp(scip, name, instance, master)
{
    SCIP_CALL_ABORT( SCIPcreate(&_pricingScip) );
    SCIP_CALL_ABORT( SCIPincludeDefaultPlugins(_pricingScip) );
    SCIP_CALL_ABORT(  SCIPcreateProbBasic(_pricingScip, "pricing_problem") );

    SCIP_CALL_ABORT( SCIPsetObjsense(_pricingScip, SCIP_OBJSENSE_MAXIMIZE) );
    

    SCIPsetMessagehdlrLogfile(_pricingScip, "pricing_BranchAndBound.log");
    SCIP_CALL_ABORT( SCIPsetIntParam(_pricingScip, "display/verblevel", 5) );
    SCIPsetMessagehdlrQuiet(_pricingScip, TRUE);

    //SCIP_CALL_ABORT( SCIPsetIntParam(_pricingScip, "limits/solutions", ObjPricerTosp::MAX_COLS) ); // Set pool of solution max size

    // TODO: Implement objective limit in the model and test this
    // ---------------------------------------------
    // Load safe counting settings
    /* SCIP_CALL_ABORT( SCIPsetParamsCountsols(_pricingScip) );

    // Limit number of solutions to enumerate
    SCIP_CALL_ABORT(
        SCIPsetLongintParam(
            _pricingScip,
            "constraints/countsols/sollimit",
            ObjPricerTosp::MAX_COLS
        )
    );

    // Store solutions
    SCIP_CALL_ABORT(
        SCIPsetBoolParam(
            _pricingScip,
            "constraints/countsols/collect",
            TRUE
        )
    ); */
    // ---------------------------------------------


    buildPricingModel();
    _pricingIter = 0;

    // // TODO : Test this
    //SCIP_CALL_ABORT( SCIPenableReoptimization(_pricingScip, TRUE) );

    // Make pricing fast
    // SCIPsetIntParam(_pricingScip, "presolving/maxrounds", 0); // Turn off presolving
    // SCIPsetIntParam(_pricingScip, "separating/maxrounds", 0); // Turn off cut generation
    // SCIPsetBoolParam(_pricingScip, "misc/allowstrongdualreds", FALSE); // Turn off dual reduction

}

Pricer_BranchAndBound::~Pricer_BranchAndBound()
{
    if (_pricingScip != nullptr)
    {
        SCIP_CALL_ABORT( SCIPfree(&_pricingScip) );
        _pricingScip = nullptr;
    }
    BMScheckEmptyMemory();
}

std::string Pricer_BranchAndBound::getPricingType() const{
    return "branch_and_bound";
}

void Pricer_BranchAndBound::buildPricingModel()
{
    
    // Create job variables y_i
    for(unsigned int i = 0; i < _n_jobs; ++i)
    {
        SCIP_VAR* var;
        SCIP_CALL_ABORT(
        SCIPcreateVarBasic(
            _pricingScip,                     // SCIP instance
            &var,                             // pointer to created variable
            ("y_" + std::to_string(i)).c_str(), // variable name
            0.0,                              // lower bound
            1.0,                              // upper bound
            0.0,                              // objective coefficient
            SCIP_VARTYPE_BINARY               // variable type
        ));

        SCIP_CALL_ABORT( SCIPaddVar(_pricingScip, var) );
        _yVars.push_back(var);
        SCIP_CALL_ABORT( SCIPreleaseVar(_pricingScip, &var) );
    }

    // Create tool variables z_t
    for(unsigned int t = 0; t < _n_tools; ++t)
    {
        SCIP_VAR* var;
        SCIP_CALL_ABORT( SCIPcreateVarBasic(
            _pricingScip,                    // SCIP instance
            &var,                           // pointer to created variable
            ("z_" + std::to_string(t)).c_str(),  // variable name
            0.0,                              // lower bound
            1.0,                              // upper bound
            0.0,                              // objective coefficient
            SCIP_VARTYPE_BINARY               // variable type
        ) );

        SCIP_CALL_ABORT( SCIPaddVar(_pricingScip, var) );
        _zVars.push_back(var);
        SCIP_CALL_ABORT( SCIPreleaseVar(_pricingScip, &var) );
    }

    // Create coefficient array filled with 1.0
    std::vector<SCIP_Real> coeffs(_n_tools, 1.0);

    // Capacity constraint
    SCIP_CONS* capCons;
    SCIP_CALL_ABORT( SCIPcreateConsBasicLinear(
        _pricingScip,
        &capCons,
        "capacity",
        _n_tools,
        _zVars.data(),
        coeffs.data(),
        -SCIPinfinity(_pricingScip),
        _capacity
    ) );

    SCIP_CALL_ABORT( SCIPaddCons(_pricingScip, capCons) );
    SCIP_CALL_ABORT( SCIPreleaseCons(_pricingScip, &capCons) );

    // Linking constraints: y_j <= z_k  for all k in T_j
    for(unsigned int j = 0; j < _n_jobs; ++j)
    {
        for(int k : _jobsTools[j])   // tools required by job j
        {
            SCIP_CONS* cons;

            SCIP_VAR* vars[2];
            SCIP_Real vals[2];

            vars[0] = _yVars[j];
            vals[0] = 1.0;

            vars[1] = _zVars[k];
            vals[1] = -1.0;

            std::string cname = "link_y" + std::to_string(j)
                            + "_z" + std::to_string(k);

            SCIP_CALL_ABORT( SCIPcreateConsBasicLinear(
                _pricingScip,
                &cons,
                cname.c_str(),
                2,                    // two variables
                vars,
                vals,
                -SCIPinfinity(_pricingScip), // no lower bound
                0.0                   // y_j - z_k <= 0
            ) );

            SCIP_CALL_ABORT( SCIPaddCons(_pricingScip, cons) );
            SCIP_CALL_ABORT( SCIPreleaseCons(_pricingScip, &cons) );
        }
    }
}


void Pricer_BranchAndBound::updateObjective(
    const std::vector<SCIP_Real>& duals)
{
    for(unsigned int i = 0; i < _n_jobs; ++i){
        SCIPchgVarObj(_pricingScip, _yVars[i], duals[i]);

        #ifdef IPDEBUG
        std::cout << "[PRICING B&B][OBJ UPDATE] y_" << i
                  << " dual = "
                  << std::scientific << std::setprecision(17)
                  << duals[i]
                  << "\n";
        #endif
    }

}


SCIP_RETCODE Pricer_BranchAndBound::pricing(SCIP* scip, bool farkas)
{
    assert(scip != nullptr);

    if(farkas)
    {
        SCIPinfoMessage(
            scip,
            nullptr,
            "\n[PRICING] Farkas pricing detected but not implemented yet.\n"
            "Stopping execution for debugging.\n\n"
        );

        SCIPABORT(); // clean SCIP way to stop
    }

    // Help write a file for later pricing analysis
    static std::vector<std::vector<SCIP_Real>> collectedDuals;

    SCIPinfoMessage(
        _pricingScip,
        NULL,
        "\n"
        "-----------------------------------------------------------------------\n"
        "[PRICING] Iteration : %d\n"
        "-----------------------------------------------------------------------\n",
        _pricingIter
    );
    _pricingIter++;

    int addedCols = 0;

    // 1 Reset pricing SCIP (remove cuts, tree, etc.)
    SCIP_CALL_ABORT( SCIPfreeTransform(_pricingScip) );

    // 2 Get dual values from master (use SCIP_Real)
    std::vector<SCIP_Real> duals(_n_jobs, 0.0);

    for (unsigned int j = 0; j < _n_jobs; ++j)
    {
        duals[j] = SCIPgetDualsolLinear(scip, _jobCoverConss[j]);
    }
    
    // 3 Update pricing objective
    updateObjective(duals);

    // Store this dual vector
    collectedDuals.push_back(duals);

    //  Set tolerance solver to select Z > 1
    SCIP_Real tol = SCIPfeastol(scip);
    SCIP_Real FO_limit = 1.0 + 2*tol;
    //SCIPsetObjlimit(_pricingScip, FO_limit); // Set artificial upper bound

    // 4 Solve pricing IP
    auto t_start = std::chrono::steady_clock::now();

    SCIP_CALL_ABORT( SCIPsolve(_pricingScip) );

    auto t_end = std::chrono::steady_clock::now();

    double bb_time =
    std::chrono::duration<double, std::milli>(t_end - t_start).count();

    std::cout << "[PRICING B&B] Branch-and-Bound time: "
            << bb_time << " ms\n";

    int nsols = SCIPgetNSols(_pricingScip);
    SCIP_SOL** sols = SCIPgetSols(_pricingScip);

    if(nsols == 0)
    {
        std::cout << "[PRICING B&B] No Column Found\n";
        return SCIP_OKAY;
    } else {
        #ifdef IPDEBUG
            std::cout << "[PRICING B&B] Columns Found in SCIP Solver : " << nsols<< std::endl;
        #endif
    }

    // 5 Loop over solutions found
    for(int s = 0; s < nsols; ++s)
    {
        SCIP_SOL* sol = sols[s];

        SCIP_Real obj = SCIPgetSolOrigObj(_pricingScip, sol);

        SCIP_Real Z = -obj;

        SCIP_Real redcost = 1.0 - obj;
        
        if( !SCIPisNegative(scip, redcost) )
            continue;

        ToolSet cfg;
        std::vector<int> jobs;

        for(unsigned int j = 0; j < _n_jobs; ++j)
            if( SCIPgetSolVal(_pricingScip, sol, _yVars[j]) > 0.5 )
                jobs.push_back(j);

        for(unsigned int t = 0; t < _n_tools; ++t)
            if( SCIPgetSolVal(_pricingScip, sol, _zVars[t]) > 0.5 )
                cfg.insert(t);

        SCIP_CALL_ABORT(
            addColumnToMaster(
                scip,
                cfg,
                jobs,
                redcost
            )
        );

        addedCols++;
    }

    if(addedCols > 0)
    {
        std::cout << "[PRICING] Added "
                  << addedCols
                  << " columns\n";
    }
    else
    {
        std::cout << "[PRICING] Optimality proven (no negative reduced cost)\n";

        // ===============================
        // WRITE DUAL PRICING FILE
        // ===============================
        //writeDualPricingFile(collectedDuals);
    }

    return SCIP_OKAY;
}


PricingResult Pricer_BranchAndBound::runBranchAndBoundAnalysis(
    const std::vector<SCIP_Real>& duals
)
{
    PricingResult result;

    SCIPfreeTransform(_pricingScip);

    updateObjective(duals);

    auto t_start = std::chrono::steady_clock::now();

    SCIP_CALL_ABORT( SCIPsolve(_pricingScip) );

    auto t_end = std::chrono::steady_clock::now();

    result.runtimeMs =
        std::chrono::duration<double, std::milli>(t_end - t_start).count();

    int nsols = SCIPgetNSols(_pricingScip);
    SCIP_SOL** sols = SCIPgetSols(_pricingScip);

    for(int s = 0; s < nsols; ++s)
    {
        SCIP_SOL* sol = sols[s];
        SCIP_Real obj = SCIPgetSolOrigObj(_pricingScip, sol);

        SCIP_Real Z = -obj;
        SCIP_Real redcost = 1.0 - obj;
        
        if( !SCIPisNegative(_pricingScip, redcost) )
            continue;

        ToolSet cfg;
        std::vector<int> jobs;

        for(unsigned int j = 0; j < _n_jobs; ++j)
            if( SCIPgetSolVal(_pricingScip, sol, _yVars[j]) > 0.5 )
                jobs.push_back(j);

        for(unsigned int t = 0; t < _n_tools; ++t)
            if( SCIPgetSolVal(_pricingScip, sol, _zVars[t]) > 0.5 )
                cfg.insert(t);

        PricingSolution ps;
        ps.tools = cfg;
        ps.jobs = jobs;
        ps.objective = obj;

        result.bestObjective =
            std::max(result.bestObjective, obj);

        result.solutions.push_back(ps);
    }

    result.nSolutions = result.solutions.size();

    return result;
}