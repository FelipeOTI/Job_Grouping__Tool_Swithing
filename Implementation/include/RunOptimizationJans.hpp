#pragma once

#include "RunOptimizationScip.hpp"

/* SCIP core includes */
#include <scip/scip.h>
#include <scip/scipdefplugins.h>

/**
 * Auxiliary class to solve a compact Minimum Set Cover
 * formulation of the Tool Switching / Job Grouping problem
 * using SCIP.
 *
 * This class is intended as:
 *  - a baseline exact solver for small instances
 *  - a validation tool for Column Generation results
 */
class RunOptimizationJans : public RunOptimizationScip{
public:
    /**
     * Constructor.
     * Initializes the SCIP environment and creates an empty problem.
     *
     * @param inst Reference to a problem instance (read-only).
     */
    explicit RunOptimizationJans(const InstanceTosp& inst, bool lpRelaxation = false, const std::string& outputPath = "");

    /**
     * Destructor.
     * Properly frees the SCIP environment.
     */
    ~RunOptimizationJans();

    /**
     * Builds and solves a compact Assymetric Formulation
     * using SCIP.
     */
    void solveExact(int timeLimitSeconds) override;   

};
