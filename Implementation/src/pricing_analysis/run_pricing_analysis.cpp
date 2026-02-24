#include "../include/InstanceTosp.hpp"
#include "../include/pricer_Tosp.hpp"
#include "../include/pricerTosp_BranchAndBound.hpp"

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

    int N;
    file >> N;

    InstanceTosp instance;
    instance.loadFromFile(instancePath);

    SCIP* scip;
    SCIP_CALL_ABORT( SCIPcreate(&scip) );
    SCIP_CALL_ABORT( SCIPincludeDefaultPlugins(scip) );

    ObjPricerTosp binaryPricer(scip, "binary", &instance, nullptr);
    Pricer_BranchAndBound bbPricer(scip, "bb", &instance, nullptr);

    std::cout << "\n=== Pricing Analysis ===\n";

    for(int k = 0; k < N; ++k)
    {
        std::vector<SCIP_Real> duals(instance.n_jobs);

        for(unsigned int j = 0; j < instance.n_jobs; ++j)
            file >> duals[j];

        std::cout << "\n--- Dual Instance " << k << " ---\n";

        auto resBinary =
            binaryPricer.runBinaryTreeAnalysis(scip, duals);

        auto resBB =
            bbPricer.runBranchAndBoundAnalysis(duals);

        std::cout << "BinaryTree: "
                  << "Best=" << resBinary.bestObjective
                  << " | Sol=" << resBinary.nSolutions
                  << " | Time=" << resBinary.runtimeMs << "ms\n";

        std::cout << "BranchBound: "
                  << "Best=" << resBB.bestObjective
                  << " | Sol=" << resBB.nSolutions
                  << " | Time=" << resBB.runtimeMs << "ms\n";
    }

    SCIPfree(&scip);

    return 0;
}