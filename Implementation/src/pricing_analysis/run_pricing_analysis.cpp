#include "InstanceTosp.hpp"
#include "pricer_Tosp.hpp"
#include "pricerTosp_BranchAndBound.hpp"
#include "RunOptimizationScip.hpp"

#include <fstream>
#include <iostream>

#include <scip/scip.h>
#include <scip/scipdefplugins.h>


int main(int argc, char** argv)
{
    if(argc < 2)
    {
        std::cout << "Usage: run_pricing_analysis <dual_file>\n";
        return 1;
    }

    std::ifstream file(argv[1]);
    if(!file.is_open())
    {
        std::cerr << "Could not open dual file\n";
        return 1;
    }

    std::string instancePath;
    std::getline(file, instancePath);
    if (!instancePath.empty() && instancePath.back() == '\r')
    instancePath.pop_back();

    std::cout << "Instance path: [" << instancePath << "]\n";

    int N;
    file >> N;

    InstanceTosp instance;
    instance.loadFromFile(instancePath);
    instance.print_summary();


    std::string logPath =
    "/home/local.isima.fr/fsotiai/shared/Project_Tool_Switching/Implementation/output/pricing_analysis.txt";

    std::ofstream logFile(logPath, std::ios::app);

    if(logFile.is_open())
    {
        logFile << "\n========================================\n";
        logFile << "Instance: " << instancePath << "\n";
        logFile << "========================================\n";
        logFile << "DualID | BinaryBest | BinarySol | BinaryTime(ms) | "
                "BBBest | BBSol | BBTime(ms)\n";
    }
    else
    {
        std::cerr << "Error opening log file\n";
    }

    RunOptimizationScip optimizer(instance);


    SCIP* scip;
    SCIP_CALL_ABORT( SCIPcreate(&scip) );
    SCIP_CALL_ABORT( SCIPincludeDefaultPlugins(scip) );

    ObjPricerTosp binaryPricer(scip, "binary", &instance, &optimizer);
    binaryPricer._maxCols = std::numeric_limits<std::size_t>::max();

    Pricer_BranchAndBound bbPricer(scip, "bb", &instance, &optimizer);

    std::cout << "\n=== Pricing Analysis ===\n";

    for(int k = 0; k < N; ++k)
    {
        std::vector<SCIP_Real> duals(instance.n_jobs);

        for(unsigned int j = 0; j < instance.n_jobs; ++j)
            file >> duals[j];

        std::cout << "\n--- Dual Instance " << k + 1 << " ---\n";

        auto resBinary =
            binaryPricer.runBinaryTreeAnalysis(scip, duals);

        auto resBB =
            bbPricer.runBranchAndBoundAnalysis(duals);

        std::cout << "BinaryTree: "
                << "Best=" << resBinary.bestObjective
                << " | Sol=" << resBinary.nSolutions
                << " | Time=" << resBinary.runtimeMs << " ms\n";

        std::cout << "BranchBound: "
                << "Best=" << resBB.bestObjective
                << " | Sol=" << resBB.nSolutions
                << " | Time=" << resBB.runtimeMs << " ms\n";

        // Write to log file
        if(logFile.is_open())
        {
            logFile << k+1 << " | "
                    << resBinary.bestObjective << " | "
                    << resBinary.nSolutions << " | "
                    << resBinary.runtimeMs << " | "
                    << resBB.bestObjective << " | "
                    << resBB.nSolutions << " | "
                    << resBB.runtimeMs << "\n";
        }
    }

    SCIPfree(&scip);

    if(logFile.is_open()){
        logFile.close();
    }
        
    return 0;
}