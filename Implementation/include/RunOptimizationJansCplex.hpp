#pragma once

#include "RunOptimizationJans.hpp"
#include <ilcplex/ilocplex.h>

class RunOptimizationJansCplex : public RunOptimizationJans
{
public:
    RunOptimizationJansCplex(
        const InstanceTosp& inst,
        bool solveLPRelaxation,
        const std::string& outputPath
    );

    virtual ~RunOptimizationJansCplex();

    virtual void solveExact( int timeLimitSeconds) override;
};