#pragma once

#include "RunOptimizationScip.hpp"

#include "objscip/objscip.h"
#include "scip/pub_var.h"

class BranchruleRF_Jobs : public scip::ObjBranchrule
{
private:
    RunOptimizationScip* _master;

public:

    BranchruleRF_Jobs(
        SCIP* scip,
        RunOptimizationScip* master
    )
        : ObjBranchrule(
            scip,
            "TOSPRyanFoster",
            "Ryan-Foster branching for TOSP",
            50000,
            -1,
            1.0
        ),
          _master(master)
    {}

    virtual SCIP_DECL_BRANCHEXECLP(scip_execlp);

    void validateBranchingConstraintsLP(SCIP* scip);
};