#include "../include/InstanceTosp.hpp"
#include "../include/RunOptimizationScip.hpp"
#include "../include/RunOptimizationJans.hpp"
#include "../include/RunOptimizationJansCplex.hpp"
#include <iostream>
#include <fstream>
#include <filesystem>

int main(int argc, char** argv)
{
    if (argc < 2) {
        std::cerr << "Usage: " << argv[0]
                  << " <instance_file> [capacity]\n";
        return 1;
    }

    std::string filename = argv[1];

    // 🔹 Print path file
    std::cout << "Instance path: " << filename << std::endl;

    InstanceTosp instance;

    if (!instance.loadFromFile(filename)) {
        std::cerr << "Error: could not load instance file "
                  << filename << std::endl;
        return 1;
    }

    // 🔹Set Capacity
    if (argc >= 3) {
        unsigned int capacity = std::stoi(argv[2]);
        instance.setCapacity(capacity);

        std::cout << "Capacity overridden by CLI: "
                  << capacity << std::endl;
    } else {
        std::cout << "Using capacity from instance file"
                  << std::endl;
    }

    //instance.print();
    instance.print_summary();

    // -----------------------------
    // Baseline optimization with SCIP
    // -----------------------------
    std::cout << "Reading Instance" << std::endl;

    int timeLimitSeconds = 3600;
    std::string logPath =
    "/home/local.isima.fr/fsotiai/Project_Tool_Switching/Implementation/output/log_cluster_large_instance.txt";
    
    std::ofstream file(logPath, std::ios::app);

    if(file.is_open())
    {
        file << "\n========================================\n";
        file << "Instance: " << filename << "\n";
        file << "========================================\n";
        file << "Model | Type | UB | LB | Gap(%) | Nodes | Time | Status\n";
        
        file.close();
    }

    RunOptimizationScip non_compact_formulation(instance, false, logPath);
    // RunOptimizationJans assymetric_formulation(instance, false, logPath);
    RunOptimizationJansCplex assymetric_formulation_cplex(instance, false, logPath);

    RunOptimizationJans assymetric_formulation_scip(instance, false, logPath);

    // Generate all feasible tool configurations
/*     std::cout << "Generating all Configs" << std::endl;
    non_compact_formulation.generateAllConfigs();  */

    std::cout << "Generating Heuristics Configs" << std::endl;
    non_compact_formulation.generateHeuristicConfigs();

    std::cout << "Generating Dietrich Configs" << std::endl;
    non_compact_formulation.generateDietrichConfigs();

    // Solve the compact Minimum Set Cover model with heuristic
    std::cout << "Solving Heuristic Set Cover" << std::endl;
    non_compact_formulation.solveSetCoverHeuristic();

    // Write best UP in log file
    non_compact_formulation.writeBestHeuristic();

    std::cout << "Lower Bound Sweeping Procedure" << std::endl;
    non_compact_formulation.getLowerBoundSweepingProcedure();

    // Solve the compact Minimum Set Cover model
    std::cout << "Solving Set Cover" << std::endl;
    non_compact_formulation.solveExact(timeLimitSeconds);

    std::cout << "============ Solving Assymetric Formulation SCIP ==============" << std::endl;
    assymetric_formulation_scip.solveExact(timeLimitSeconds);

    std::cout << "============ Solving Assymetric Formulation CPLEX ==============" << std::endl;
    assymetric_formulation_cplex.solveExact(timeLimitSeconds);
    
    // Optional: inspect chosen configurations
    /* const auto& chosen = non_compact_formulation.getChosenCombinations();
    std::cout << "Chosen configurations:\n";
    for (size_t i = 0; i < chosen.size(); ++i) {
        std::cout << "  Config " << i << ": ";
        for (int t : chosen[i])
            std::cout << t << " ";
        std::cout << "\n";
    }  */

    return 0;
}
