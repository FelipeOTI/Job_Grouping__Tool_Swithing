#include "pricer_Tosp.hpp"
#include "RunOptimizationScip.hpp"
#include <iomanip>
// #define SCIP_DEBUG
// #define BINARY_TREE_DEBUG

ObjPricerTosp::ObjPricerTosp(
    SCIP* scip,
    const char* name,
    const InstanceTosp* instance,
    RunOptimizationScip* master
): ObjPricer(
      scip,
      name,
      "Pricing for Tool Switching / Job Grouping (TOSP)",
      0,          // priority
      TRUE        // delay pricing
  ),
  _capacity(instance->capacity),
  _n_jobs(instance->n_jobs),
  _n_tools(instance->n_tools),
  _jobsTools(instance->jobsTools),
  _toolsJobs(instance->toolsJobs),
  _job_Ntools_ti(instance->job_Ntools_ti),
  _master(master),
  _configVars(master->configVars),
  _jobCoverConss(master->jobCoverConss),
  _jobCoveringConfigs(master->jobCoveringConfigs) {}


ObjPricerTosp::~ObjPricerTosp() {}

std::string ObjPricerTosp::getPricingType() const{
    return "binary_tree";
}

void ObjPricerTosp::writeDualPricingFile(
    const std::vector<std::vector<SCIP_Real>>& collectedDuals
) const {
    if(collectedDuals.empty())
        return;

    // 1) Extract instance path
    std::string fullPath = _master->instance.instance_path;

    // Extract file name only
    std::string instanceName =
        fullPath.substr(fullPath.find_last_of("/\\") + 1);

    // Remove extension
    size_t dotPos = instanceName.find_last_of('.');
    if(dotPos != std::string::npos)
        instanceName = instanceName.substr(0, dotPos);

    // 2) Output directory
    std::string outputDir =
        "/home/local.isima.fr/fsotiai/shared/"
        "Project_Tool_Switching/Implementation/"
        "Instances/data_pricing_analysis/";

    // Ensure directory exists
    std::filesystem::create_directories(outputDir);

    // 3) Build filename
    std::string filename =
        outputDir + getPricingType() + "_" + instanceName + ".txt";

    std::cout << "\n[PRICING] Writing dual file to:\n"
              << filename << "\n\n";

    std::ofstream file(filename);

    if (!file.is_open())
    {
        std::cerr << "[ERROR] Could not open: "
                  << filename << "\n";
        return;
    }

    // Write instance path
    file << fullPath << "\n";

    // Write number of dual vectors
    file << collectedDuals.size() << "\n";

    // Write dual vectors
    for (const auto& vec : collectedDuals)
    {
        for (size_t j = 0; j < vec.size(); ++j)
        {
            file << std::scientific
                 << std::setprecision(17)
                 << vec[j];

            if (j + 1 < vec.size())
                file << " ";
        }
        file << "\n";
    }

    file.close();

    std::cout << "[PRICING] Dual file written successfully.\n"
              << "[PRICING] #Dual vectors: "
              << collectedDuals.size() << "\n";
}


SCIP_DECL_PRICERINIT(ObjPricerTosp::scip_init){
    for(unsigned int j = 0; j < _n_jobs; ++j)
        {
            SCIP_CALL( SCIPgetTransformedCons(scip,
                                            _jobCoverConss[j],
                                            &_jobCoverConss[j]) );
        }
    
    for (auto& col : _configVars)
    {
        if (col.var_ptr != nullptr)
        {
            SCIP_CALL( SCIPgetTransformedVar(
                scip,
                col.var_ptr,
                &col.var_ptr
            ));
        }
    } 

    return SCIP_OKAY;
}

/* ===============================
    Binary Tree Search
    =============================== */
void ObjPricerTosp::binarySearch(
    SCIP* scip,
    int depth,
    const std::vector<int>& jobOrder,
    const std::vector<SCIP_Real>& duals,
    PricingNode& current,
    std::vector<PricingNode>& solutions
) const
{
    if (solutions.size() >= MAX_COLS)
        return;

    if (depth == static_cast<int>(jobOrder.size()))
    {
    
    #ifdef BINARY_TREE_DEBUG
            std::cout << "\n[LEAF NODE]\n";
            std::cout << "  dualSum = "
                    << std::scientific
                    << std::setprecision(17)
                    << current.dualSum << "\n";
    #endif

        if (SCIPisGT(scip, current.dualSum, 1.0))
            solutions.push_back(current);

        return;
    }

    int job = jobOrder[depth];

    // LEFT branch
    binarySearch(scip, depth + 1, jobOrder, duals, current, solutions);

    if (solutions.size() >= MAX_COLS)
        return;

    // RIGHT branch

    std::vector<int> insertedTools;
    for (int t : _jobsTools[job])
        if (current.tools.count(t) == 0)
            insertedTools.push_back(t);

    if (current.tools.size() + insertedTools.size() > _capacity)
        return;

    for (int t : insertedTools)
        current.tools.insert(t);

    current.jobs.push_back(job);
    current.dualSum += duals[job];

    binarySearch(scip, depth + 1, jobOrder, duals, current, solutions);

    current.dualSum -= duals[job];
    current.jobs.pop_back();

    for (int t : insertedTools)
        current.tools.erase(t);
}


SCIP_RETCODE ObjPricerTosp::addColumnToMaster(
    SCIP* scip,
    const ToolSet& cfg,
    const std::vector<int>& jobs,
    double reducedCost
)
{
    // Check duplicate configuration
    for(const auto& cvar : _configVars){
        if(cvar.config == cfg){

            #ifdef SCIP_DEBUG
                // Discover a new job that this configuration cover to have reduced cost valid
                // Write the redundant variable but adding new cover job 
                std::cout << "\n\n[PRICING][DEBUG] Find Identical Variable\n"
                        << "  Tools: " << toolSetToString(cfg) << "\n";
            #endif
        }
    }

    SCIP_VAR* var = nullptr;
    std::string name = "cfg_" + toolSetToString(cfg);

    SCIP_CALL_ABORT( SCIPcreateVar(
        scip,
        &var,
        name.c_str(),
        0.0,
        SCIPinfinity(scip),
        1.0,
        SCIP_VARTYPE_CONTINUOUS,
        FALSE, FALSE,
        nullptr, nullptr, nullptr, nullptr, nullptr
    ));

    SCIP_CALL_ABORT( SCIPaddPricedVar(scip, var, 1.0) );

    for(int j : jobs)
    {
        SCIP_CALL_ABORT(
            SCIPaddCoefLinear(scip, _jobCoverConss[j], var, 1.0)
        );

        _jobCoveringConfigs[j].push_back(_configVars.size());
    }

    _configVars.push_back({cfg, var});
    #ifdef SCIP_DEBUG
        std::cout << "[PRICING][DEBUG] Added config "
                << toolSetToString(cfg)
                << " | reducedCost=" << reducedCost
                << " | jobs={ ";
        for(int j : jobs)
            std::cout << j << " ";
        std::cout << "}\n";
    #endif 

    SCIP_CALL_ABORT( SCIPreleaseVar(scip, &var) );

    return SCIP_OKAY;
}


SCIP_RETCODE ObjPricerTosp::pricing(
    SCIP* scip
)
{
    int addedCols = 0;

    assert(scip != nullptr);

    // Help write a file for later pricing analysis
    static std::vector<std::vector<SCIP_Real>> collectedDuals;

    // 1) Read duals using SCIP_Real
    std::vector<SCIP_Real> duals(_n_jobs, 0.0);

    for (unsigned int j = 0; j < _n_jobs; ++j)
    {
        duals[j] = SCIPgetDualsolLinear(scip, _jobCoverConss[j]);

    #ifdef BINARY_TREE_DEBUG
            std::cout << "  job " << j << " -> "
                    << std::scientific
                    << std::setprecision(17)
                    << duals[j] << "\n";
    #endif
    }

    // Store this dual vector
    collectedDuals.push_back(duals);

    // 2) Build filtered jobOrder eliminating jobs that has T_j = Capacity
    // and jobs with duals = 0
    std::vector<int> jobOrder;

    for (unsigned int j = 0; j < _n_jobs; ++j)
    {
        // Use SCIP tolerance 
        if (SCIPisZero(scip, duals[j]))
            continue;

        if (_jobsTools[j].size() == _capacity)
            continue;

        jobOrder.push_back(j);
    }

    std::sort(jobOrder.begin(), jobOrder.end(),
        [&](int a, int b)
        {
            return SCIPisLT(scip, duals[a], duals[b]);
        });

    #ifdef BINARY_TREE_DEBUG
        std::cout << "\n[PRICING] Filtered job order: { ";
        for (int j : jobOrder)
            std::cout << j << " ";
        std::cout << "}\n";
    #endif

    PricingNode current;
    std::vector<PricingNode> solutions;

    auto t_start = std::chrono::steady_clock::now();

    binarySearch(scip, 0, jobOrder, duals, current, solutions);

    auto t_end = std::chrono::steady_clock::now();

    double tree_time =
        std::chrono::duration<double, std::milli>(t_end - t_start).count();

    std::cout << "[PRICING] Binary tree time: "
              << tree_time << " ms\n";

    // 3) Check reduced cost using SCIP tolerance
    for (const PricingNode& sol : solutions)
    {
        if ( !SCIPisGT(scip, sol.dualSum, 1.0) )
            continue;

        SCIP_CALL_ABORT(
            addColumnToMaster(
                scip,
                sol.tools,
                sol.jobs,
                sol.dualSum
            )
        );

        addedCols++;
    }

    if (addedCols > 0)
    {
        std::cout << "[PRICING] SCIP add variables: "
                  << addedCols
                  << " | Current SCIP vars: "
                  << SCIPgetNVars(scip)
                  << std::endl;
    }
    else
    {
        std::cout << "[PRICING] Proof optimality\n";

        // ===============================
        // WRITE DUAL PRICING FILE
        // ===============================
        writeDualPricingFile(collectedDuals);
    }

    return SCIP_OKAY;
}



SCIP_DECL_PRICERREDCOST(ObjPricerTosp::scip_redcost)
{
   SCIPdebugMsg(scip, "call scip_redcost ...\n");
   /* set result pointer, see above */
   *result = SCIP_SUCCESS;
   /* call pricing routine */
   SCIP_CALL( pricing(scip) );
   return SCIP_OKAY;
}



PricingResult ObjPricerTosp::runBinaryTreeAnalysis(
    SCIP* scip,
    const std::vector<SCIP_Real>& duals
)
{
    PricingResult result;

    std::vector<int> jobOrder;

    for (unsigned int j = 0; j < _n_jobs; ++j)
    {
        if (SCIPisZero(scip, duals[j]))
            continue;

        if (_jobsTools[j].size() == _capacity)
            continue;

        jobOrder.push_back(j);
    }

    std::sort(jobOrder.begin(), jobOrder.end(),
        [&](int a, int b)
        {
            return SCIPisLT(scip, duals[a], duals[b]);
        });

    PricingNode current;
    std::vector<PricingNode> solutions;

    auto t_start = std::chrono::steady_clock::now();

    binarySearch(scip, 0, jobOrder, duals, current, solutions);

    auto t_end = std::chrono::steady_clock::now();

    result.runtimeMs =
        std::chrono::duration<double, std::milli>(t_end - t_start).count();

    for (const PricingNode& sol : solutions)
    {
        if (!SCIPisGT(scip, sol.dualSum, 1.0))
            continue;

        PricingSolution ps;
        ps.tools = sol.tools;
        ps.jobs = sol.jobs;
        ps.objective = sol.dualSum;

        result.bestObjective =
            std::max(result.bestObjective, sol.dualSum);

        result.solutions.push_back(ps);
    }

    result.nSolutions = result.solutions.size();

    return result;
}