#include "../include/InstanceTosp.hpp"
#include "../include/RunOptimizationScip.hpp"
#include "../include/RunOptimizationJans.hpp"
#include "../include/RunOptimizationJansCplex.hpp"

#include <filesystem>
#include <iostream>

namespace fs = std::filesystem;

int main(int argc, char** argv)
{
    if(argc < 2)
    {
        std::cerr << "Usage: " << argv[0]
                  << " <instance_folder> [time_limit_seconds]\n";
        return 1;
    }

    std::string folder = argv[1];

    // Optional time limit argument
    int timeLimitSeconds = 3600;

    if(argc >= 3)
    {
        timeLimitSeconds = std::stoi(argv[2]);
        std::cout << "Using custom time limit: "
                  << timeLimitSeconds << " seconds\n";
    }
    else
    {
        std::cout << "Using default time limit: 3600 seconds\n";
    }

    for(const auto& entry : fs::directory_iterator(folder))
    {
        if(entry.path().extension() != ".txt")
            continue;

        std::string filename = entry.path();

        std::cout << "\n====================================\n";
        std::cout << "Running instance: " << filename << "\n";
        std::cout << "====================================\n";

        InstanceTosp instance;

        if(!instance.loadFromFile(filename))
        {
            std::cerr << "Could not load instance\n";
            continue;
        }

        instance.print_summary();

        std::string logPath =
        "/home/local.isima.fr/fsotiai/Project_Tool_Switching/Implementation/output/log_cluster_large_instance.txt";

        std::ofstream output_file(logPath, std::ios::app);

        if(output_file.is_open())
        {
            output_file << "\n========================================\n";
            output_file << "Instance: " << filename << "\n";
            output_file << "========================================\n";
            output_file << "Model | Type | UB | LB | Gap(%) | Nodes | Time | Status\n";
            
            output_file.close();
        }

        RunOptimizationScip scip_model(instance,false,logPath);
/*         RunOptimizationJans arf_scip(instance,false,logPath); */
        RunOptimizationJansCplex arf_cplex(instance,false,logPath);

        RunOptimizationScip LP_scip_model(instance,true,logPath);
/*         RunOptimizationJans LP_arf_scip(instance,true,logPath); */
        RunOptimizationJansCplex LP_arf_cplex(instance,true,logPath);

        
        // Upper bound
        scip_model.generateHeuristicConfigs();
        scip_model.generateDietrichConfigs();
        scip_model.solveSetCoverHeuristic();
        scip_model.writeBestHeuristic();

        // Lower Bound
        scip_model.getLowerBoundSweepingProcedure();

        LP_scip_model.generateHeuristicConfigs();
        LP_scip_model.generateDietrichConfigs();
        LP_scip_model.solveSetCoverHeuristic();
        LP_scip_model.solveExact(timeLimitSeconds);

        //LP_arf_scip.solveExact(timeLimitSeconds);
        LP_arf_cplex.solveExact(timeLimitSeconds);

        // MIP models
        scip_model.solveExact(timeLimitSeconds);
        //arf_scip.solveExact(timeLimitSeconds);
        arf_cplex.solveExact(timeLimitSeconds);
    }

    return 0;
}