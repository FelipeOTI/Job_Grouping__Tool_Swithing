#pragma once
#include "scip/scip.h"
#include <vector>

using ToolSet = std::set<int>;
using JobSet = std::set<int>;

struct configVars_struct
{
    ToolSet   config;     // semantic meaning (tool configuration)
    std::vector<int> jobsCovered;  // jobs covered by this column
    SCIP_VAR* var_ptr;    // SCIP variable representing this column

};

