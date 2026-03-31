#include "pricer_Tosp.hpp"
#include "RunOptimizationScip.hpp"
#include "vardata_tosp.hpp"

#include <iomanip>
// #define SCIP_DEBUG
// #define BINARY_TREE_DEBUG
// #define PRICER_ADD_DEBUG
// #define PROPAGATION_DEBUG
// #define PRICING_LOG


#include <unordered_map>

// Helper to merging jobs with SAME branching constrains 
static int findSet(std::vector<int>& parent, int x)
{
    if(parent[x] != x)
        parent[x] = findSet(parent, parent[x]);
    return parent[x];
}
static void unite(std::vector<int>& parent, int a, int b)
{
    a = findSet(parent,a);
    b = findSet(parent,b);
    if(a != b)
        parent[b] = a;
}

ObjPricerTosp::ObjPricerTosp(
    SCIP* scip,
    const char* name,
    const InstanceTosp* instance,
    RunOptimizationScip* master,
    std::size_t maxCols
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
  _jobCoveringConfigs(master->jobCoveringConfigs),
  _maxCols(maxCols) {}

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



void ObjPricerTosp::readBranchingConstraints(
    SCIP* scip,
    std::vector<int>& parent,
    std::vector<std::pair<int,int>>& diffPairs
)
{
    SCIP_CONSHDLR* samediff_hdlr =
        SCIPfindConshdlr(scip,"samediff");

    SCIP_CONS** conss =
        SCIPconshdlrGetConss(samediff_hdlr);

    int nconss =
        SCIPconshdlrGetNConss(samediff_hdlr);

    for(int c=0;c<nconss;c++)
    {
        if(!SCIPconsIsActive(conss[c]))
            continue;

        SCIP_ConsData* data =
            (SCIP_ConsData*) SCIPconsGetData(conss[c]);

        if(data->same)
            unite(parent,data->job1,data->job2);
        else
            diffPairs.push_back({data->job1,data->job2});
    }
}

void ObjPricerTosp::buildSameComponents(
    std::vector<int>& parent,
    std::vector<std::vector<int>>& components
)
{
    components.clear();
    _rootToArtJob.assign(_n_jobs, -1);

    std::unordered_map<int,int> rootToComp;

    for(int j = 0; j < _n_jobs; j++)
    {
        int root = findSet(parent, j);

        auto it = rootToComp.find(root);

        if(it == rootToComp.end())
        {
            int compIndex = components.size();
            rootToComp[root] = compIndex;
            components.push_back({});
        }

        int compIndex = rootToComp[root];

        components[compIndex].push_back(j);
        _rootToArtJob[j] = compIndex;
    }
}

void ObjPricerTosp::buildArtificialJobs(
    const std::vector<std::vector<int>>& components,
    const std::vector<SCIP_Real>& duals
)
{
#ifdef PROPAGATION_DEBUG
std::cout << "\n=====================================\n";
std::cout << "[PRICING DEBUG] SAME Components\n";
for(size_t c = 0; c < components.size(); ++c)
{
    std::cout << "Component " << c << " : { ";

    for(int j : components[c])
        std::cout << j << " ";

    std::cout << "}\n";
}

std::cout << "Total components: "
          << components.size()
          << "\n";

std::cout << "=====================================\n";
#endif

    _artJobs.clear();
    _artJobsTools.clear();
    _artDuals.clear();

    for(size_t aj = 0; aj < components.size(); aj++)
    {
        const auto& comp = components[aj];

        if(comp.empty())
        {
            std::cout << "[ERROR] Empty SAME component\n";
            continue;
        }

        _artJobs.push_back(comp);

        ToolSet tools;
        SCIP_Real dualSum = 0.0;

        for(int j : comp)
        {
            dualSum += duals[j];

            for(int t : _jobsTools[j])
                tools.insert(t);
        }

        _artJobsTools.push_back(tools);
        _artDuals.push_back(dualSum);
    }

#ifdef PROPAGATION_DEBUG
    std::cout << "\nJob -> Artificial Job mapping\n";

    for(int j = 0; j < _n_jobs; j++)
    {
        std::cout << "Job " << j
                  << " -> AJ "
                  << _rootToArtJob[j]
                  << "\n";
    }
    std::cout << "=====================================\n";
#endif
}

void ObjPricerTosp::buildArtificialDiffGraph(
    const std::vector<std::pair<int,int>>& diffPairs,
    const std::vector<int>& parent
)
{
    int nArtJobs = _artJobs.size();

    _artDiffAdj.clear();
    _artDiffAdj.resize(nArtJobs);

    for(const auto& p : diffPairs)
    {
        int aj = _rootToArtJob[p.first];
        int bj = _rootToArtJob[p.second];

        if(aj == bj)
            continue;

        _artDiffAdj[aj].push_back(bj);
        _artDiffAdj[bj].push_back(aj);
    }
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
    std::vector<PricingNode>& solutions,
    bool farkas
) const
{
    if (solutions.size() >= _maxCols)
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

        bool improving;
        if(farkas)
            improving = SCIPisGT(scip, current.dualSum, 0.0);
        else
            improving = SCIPisGT(scip, current.dualSum, 1.0);

        if(improving)
            solutions.push_back(current);

        return;
    }

    int job = jobOrder[depth];

    // LEFT branch
    binarySearch(scip, depth + 1, jobOrder, duals, current, solutions, farkas);

    if (solutions.size() >= _maxCols)
        return;

    //// ===== MODIFIED =====
    // tools come from artificial jobs
    std::vector<int> insertedTools;

    for (int t : _artJobsTools[job])
        if (current.tools.count(t) == 0)
            insertedTools.push_back(t);

    if (current.tools.size() + insertedTools.size() > _capacity)
        return;

    if (current.prohibited[job])
        return;

    // Add artificial job
    for (int t : insertedTools)
        current.tools.insert(t);

    current.jobs.push_back(job);
    current.dualSum += duals[job];

    //// ===== MODIFIED =====
    // DIFFER propagation on artificial jobs
    std::vector<int> newlyProhibited;

    for (int k : _artDiffAdj[job])
    {
        if (!current.prohibited[k])
        {
            current.prohibited[k] = true;
            newlyProhibited.push_back(k);
        }
    }

    binarySearch(scip, depth + 1, jobOrder, duals, current, solutions, farkas);

    current.dualSum -= duals[job];
    current.jobs.pop_back();

    for (int k : newlyProhibited)
        current.prohibited[k] = false;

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
    SCIP_VARTYPE vartype = _master->solveLPRelaxation ? SCIP_VARTYPE_CONTINUOUS : SCIP_VARTYPE_BINARY;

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

    SCIP_CALL_ABORT(
        SCIPcreateVarBasic(
            scip,
            &var,
            name.c_str(),
            0.0,
            1.0,
            1.0,
            vartype
        )
    );

    for(int j : jobs)
    {
        SCIP_CALL_ABORT(
            SCIPaddCoefLinear(scip, _jobCoverConss[j], var, 1.0)
        );

        _jobCoveringConfigs[j].push_back(_configVars.size());
    }

    // Allocate vardata
    SCIP_VARDATA* vardata = new SCIP_VARDATA();
    vardata->jobsCovered = jobs;
    // Attach vardata to SCIP variable
    SCIPvarSetData(var, vardata); 
    SCIPvarSetDeltransData(var, varDelTransTosp);

    SCIP_CALL_ABORT( SCIPaddPricedVar(scip, var, 1.0) );
    // TODO : try it to change probindex as in binpacking example 
    // SCIP_CALL_ABORT( SCIPchgVarUbLazy(scip, var, 1.0) );

    _configVars.push_back({ cfg, jobs, var });

    #ifdef PRICER_ADD_DEBUG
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
    SCIP* scip,
    bool farkas
)
{
    assert(scip != nullptr);

    int addedCols = 0;

    static std::vector<std::vector<SCIP_Real>> collectedDuals;

    /* ==========================================
       1) Read dual values
       ========================================== */

    std::vector<SCIP_Real> duals(_n_jobs, 0.0);

    for (unsigned int j = 0; j < _n_jobs; ++j)
    {
        if(farkas){
            duals[j] = SCIPgetDualfarkasLinear(scip, _jobCoverConss[j]);
        } else {
            duals[j] = SCIPgetDualsolLinear(scip, _jobCoverConss[j]);
        }
            
        #ifdef BINARY_TREE_DEBUG
                std::cout << "  job " << j << " -> "
                        << std::scientific
                        << std::setprecision(17)
                        << duals[j] << "\n";
        #endif
    }

    collectedDuals.push_back(duals);

    /* ==========================================
       2) Read branching constraints
       ========================================== */

    std::vector<int> parent(_n_jobs);

    for(int i=0;i<_n_jobs;i++)
        parent[i] = i;

    std::vector<std::pair<int,int>> diffPairs;

    readBranchingConstraints(
        scip,
        parent,
        diffPairs
    );

    /* ==========================================
       3) Build SAME components
       ========================================== */

    std::vector<std::vector<int>> components;

    buildSameComponents(
        parent,
        components
    );

    /* ==========================================
       4) Build artificial jobs
       ========================================== */

    buildArtificialJobs(
        components,
        duals
    );

    /* ==========================================
       5) Build artificial DIFFER graph
       ========================================== */

    buildArtificialDiffGraph(
        diffPairs,
        parent
    );

    debugArtificialJobs(scip);

    int nArtJobs = _artJobs.size();

    /* ==========================================
       6) Build candidate job order
       ========================================== */

    std::vector<int> jobOrder;

    for (int j = 0; j < nArtJobs; ++j)
    {
        if(!farkas && SCIPisZero(scip, _artDuals[j]))
            continue;

        if (_artJobsTools[j].size() == _capacity)
            continue;

        jobOrder.push_back(j);
    }

    std::sort(jobOrder.begin(), jobOrder.end(),
        [&](int a, int b)
        {
            return SCIPisLT(scip, _artDuals[a], _artDuals[b]);
        });

#ifdef BINARY_TREE_DEBUG
    std::cout << "\n[PRICING] Filtered artificial job order: { ";
    for (int j : jobOrder)
        std::cout << j << " ";
    std::cout << "}\n";
#endif

    /* ==========================================
       7) Run pricing tree
       ========================================== */

    PricingNode current;

    current.prohibited.assign(nArtJobs,false);

    std::vector<PricingNode> solutions;

    auto t_start = std::chrono::steady_clock::now();

    binarySearch(
        scip,
        0,
        jobOrder,
        _artDuals,
        current,
        solutions,
        farkas
    );

    auto t_end = std::chrono::steady_clock::now();

    double tree_time =
        std::chrono::duration<double, std::milli>(t_end - t_start).count();

    #ifdef PRICING_LOG
    std::cout << "[PRICING] Binary tree time: "
              << tree_time << " ms\n";
    #endif

    /* ==========================================
       8) Add columns to master
       ========================================== */

    for (const PricingNode& sol : solutions)
    {
        if(farkas)
        {
            if(!SCIPisGT(scip, sol.dualSum, 0.0))
                continue;
        }
        else
        {
            if(!SCIPisGT(scip, sol.dualSum, 1.0))
                continue;
        }

        std::vector<int> expandedJobs;

        for(int aj : sol.jobs)
        {
            expandedJobs.insert(
                expandedJobs.end(),
                _artJobs[aj].begin(),
                _artJobs[aj].end()
            );
        }

        SCIP_CALL_ABORT(
            addColumnToMaster(
                scip,
                sol.tools,
                expandedJobs,
                sol.dualSum
            )
        );

        addedCols++;
    }

    #ifdef PRICING_LOG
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
        if(farkas){
            std::cout << "[FARKAS][PRICING] Proof infeasibility\n";
        } else {
            std::cout << "[PRICING] Proof optimality\n";
        }
        
    }
    #endif

    if (addedCols == 0){
        if(farkas){
            std::cout << "[FARKAS][PRICING] Proof infeasibility\n";
        }
    }

    return SCIP_OKAY;
}


SCIP_DECL_PRICERREDCOST(ObjPricerTosp::scip_redcost)
{
    SCIPdebugMsg(scip, "call scip_redcost ...\n");

    *result = SCIP_SUCCESS;

    SCIP_CALL( pricing(scip, false) );

    return SCIP_OKAY;
}

SCIP_DECL_PRICERFARKAS(ObjPricerTosp::scip_farkas)
{
    SCIPdebugMsg(scip, "call scip_farkas ...\n");
    std::cout << "[FARKAS][PRICER] scip_farkas called\n";
    *result = SCIP_SUCCESS;

    SCIP_CALL( pricing(scip, true) );

    return SCIP_OKAY;
}



void ObjPricerTosp::debugArtificialJobs(
    SCIP* scip
) const
{
#ifdef PROPAGATION_DEBUG

    std::cout << "\n=====================================\n";
    std::cout << "[PRICING DEBUG] Artificial Jobs\n";
    std::cout << "Node: "
              << SCIPnodeGetNumber(SCIPgetCurrentNode(scip))
              << "\n";

    for(size_t aj = 0; aj < _artJobs.size(); ++aj)
    {
        std::cout << "\nArtificial Job " << aj << "\n";

        std::cout << "  Original jobs: { ";
        for(int j : _artJobs[aj])
            std::cout << j << " ";
        std::cout << "}\n";

        std::cout << "  Tools: ";
        std::cout << toolSetToString(_artJobsTools[aj]) << "\n";

        std::cout << "  Dual: "
                  << std::scientific
                  << std::setprecision(17)
                  << _artDuals[aj]
                  << "\n";

        std::cout << "  DIFFER neighbors: { ";
        for(int nb : _artDiffAdj[aj])
            std::cout << nb << " ";
        std::cout << "}\n";
    }

    std::cout << "\nTotal artificial jobs: "
              << _artJobs.size()
              << "\n";

    std::cout << "=====================================\n\n";
#endif
}


PricingResult ObjPricerTosp::runBinaryTreeAnalysis(
    SCIP* scip,
    const std::vector<SCIP_Real>& duals
)
{    
    PricingResult result;

    _artJobs.clear();
    _artJobsTools.clear();
    _artDuals.clear();
    _artDiffAdj.clear();
    _rootToArtJob.clear();

    _artJobs.resize(_n_jobs);
    _artJobsTools.resize(_n_jobs);
    _artDuals.resize(_n_jobs);
    _artDiffAdj.resize(_n_jobs);
    _rootToArtJob.resize(_n_jobs);

    for(int j = 0; j < _n_jobs; ++j)
    {
        _artJobs[j] = {j};

        _artJobsTools[j] =
            ToolSet(_jobsTools[j].begin(), _jobsTools[j].end());

        _artDuals[j] = duals[j];
        _rootToArtJob[j] = j;
    }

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
    current.prohibited.assign(_n_jobs, false);
    std::vector<PricingNode> solutions;

    auto t_start = std::chrono::steady_clock::now();

    binarySearch(scip, 0, jobOrder, duals, current, solutions, false);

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