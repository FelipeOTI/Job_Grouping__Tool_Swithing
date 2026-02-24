#pragma once

#include "InstanceTosp.hpp"
#include "configVars_struct.hpp"
#include "PricingResult.hpp"

#include "objscip/objscip.h"
#include "scip/pub_var.h"

#include <vector>
#include <map>
#include <fstream>
#include <sstream>
#include <filesystem>

// forward declaration
class RunOptimizationScip;

struct PricingNode
{
   std::vector<int> jobs;
   std::set<int> tools;
   SCIP_Real dualSum = 0.0;
};

/** pricer class */
class ObjPricerTosp : public scip::ObjPricer 
{
public:
    ObjPricerTosp(
      SCIP* scip,                                  /**< SCIP pointer */
      const char* name,                            /**< name of pricer */
      const InstanceTosp* instance,                /**< instance data */
      RunOptimizationScip* master                /**< master problem owner */
    );

   /** Destructs the pricer object. */
   virtual ~ObjPricerTosp();

   static constexpr std::size_t MAX_COLS = 100;
   
   virtual SCIP_RETCODE pricing( SCIP* scip );

   PricingResult runBinaryTreeAnalysis(
    SCIP* scip,
    const std::vector<SCIP_Real>& duals
   );

   SCIP_RETCODE addColumnToMaster(
    SCIP* scip,
    const ToolSet& cfg,
    const std::vector<int>& jobs,
    double reducedCost
   );

   void binarySearch(
      SCIP* scip,
      int depth,
      const std::vector<int>& jobOrder,
      const std::vector<double>& duals,
      PricingNode& current,
      std::vector<PricingNode>& solutions) const;
 
   /** initialization method of variable pricer (called after problem was transformed) */
   /* virtual SCIP_DECL_PRICERINIT(scip_init); */
   virtual SCIP_DECL_PRICERINIT(scip_init);

   /** reduced cost pricing method of variable pricer for feasible LPs */
   virtual SCIP_DECL_PRICERREDCOST(scip_redcost);

   // String indicating pricing algorithm
   virtual std::string getPricingType() const;

   // write duals file to run pricing analysis
   void writeDualPricingFile(
        const std::vector<std::vector<SCIP_Real>>& collectedDuals
   ) const;

   /* ===============================
       Instance data
       =============================== */
   const unsigned int _capacity;
   const unsigned int _n_jobs;
   const unsigned int _n_tools;

   const std::vector<std::vector<int>>& _jobsTools;
   const std::vector<std::vector<int>>& _toolsJobs;
   const std::vector<int>& _job_Ntools_ti;

   /* ===============================
      Master problem data (SCIP objects)
      =============================== */

   RunOptimizationScip* _master;

   std::vector<configVars_struct> _configVars;    // existing columns
   std::vector<SCIP_CONS*> _jobCoverConss;  // one per job
   std::map<int, std::vector<int>>& _jobCoveringConfigs;
};
 