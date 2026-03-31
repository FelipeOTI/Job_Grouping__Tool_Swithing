#pragma once
#include "scip/scip.h"
#include <vector>

/* SCIP expects this exact struct name */
struct SCIP_VarData
{
    std::vector<int> jobsCovered;
};

/* Declare deletion callback */
SCIP_DECL_VARDELTRANS(varDelTransTosp);

/* creation helper */
/* SCIP_RETCODE SCIPcreateVarTosp(
    SCIP* scip,
    SCIP_VAR** var,
    const char* name,
    SCIP_Real lb,
    SCIP_Real ub,
    SCIP_Real obj,
    SCIP_VARTYPE vartype,
    const std::vector<int>& jobsCovered
); */