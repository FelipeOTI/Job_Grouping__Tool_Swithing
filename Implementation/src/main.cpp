#include "../include/InstanceTosp.hpp"
#include "../include/RunOptimizationScip.hpp"
#include <iostream>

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

    // instance.print();
    instance.print_summary();


    // -----------------------------
    // Baseline optimization with SCIP
    // -----------------------------

    std::cout << "Reading Instance" << std::endl;
    RunOptimizationScip optimizer(instance);

    std::cout << "Lower Bound Sweeping Procedure" << std::endl;
    optimizer.getLowerBoundSweepingProcedure();

    // Generate all feasible tool configurations
/*     std::cout << "Generating all Configs" << std::endl;
    optimizer.generateAllConfigs();  */

    std::cout << "Generating Heuristics Configs" << std::endl;
    optimizer.generateHeuristicConfigs();

    std::cout << "Generating Dietrich Configs" << std::endl;
    optimizer.generateDietrichConfigs();

    // Solve the compact Minimum Set Cover model with heuristic
    std::cout << "Solving Heuristic Set Cover" << std::endl;
    optimizer.solveSetCoverHeuristic();

    // Solve the compact Minimum Set Cover model
    std::cout << "Solving Set Cover" << std::endl;
    optimizer.solveSetCover();
    
    // Optional: inspect chosen configurations
    /* const auto& chosen = optimizer.getChosenCombinations();
    std::cout << "Chosen configurations:\n";
    for (size_t i = 0; i < chosen.size(); ++i) {
        std::cout << "  Config " << i << ": ";
        for (int t : chosen[i])
            std::cout << t << " ";
        std::cout << "\n";
    }  */

    return 0;
}
