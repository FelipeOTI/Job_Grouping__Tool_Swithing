#pragma once

#include "InstanceTosp.hpp"
#include "configVars_struct.hpp"
#include "pricer_Tosp.hpp"
#include "PricingResult.hpp"

#include "objscip/objscip.h"
#include "scip/pub_var.h"

#include <vector>
#include <map>
#include <string>
#include <filesystem>

// forward declaration
class RunOptimizationScip;

class Pricer_BranchAndBound : public ObjPricerTosp
{
public:
    Pricer_BranchAndBound(
        SCIP* scip,
        const char* name,
        const InstanceTosp* instance,
        RunOptimizationScip* master
    );
 
    virtual ~Pricer_BranchAndBound();

    virtual std::string getPricingType() const override;

    virtual SCIP_RETCODE pricing(SCIP* scip, bool farkas) override;

    PricingResult runBranchAndBoundAnalysis(
    const std::vector<SCIP_Real>& duals
    );

    SCIP* _pricingScip;

    std::vector<SCIP_VAR*> _yVars; // job variables
    std::vector<SCIP_VAR*> _zVars; // tool variables

    int _pricingIter;

    void buildPricingModel();
    void updateObjective(const std::vector<double>& duals);
};
