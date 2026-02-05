#include "RunOptimization.hpp"
#include <numeric>
#include <iostream>

ILOSTLBEGIN

RunOptimization::RunOptimization(const InstanceTosp& inst)
    : instance(inst) { }

void RunOptimization::extractAllTools() {
    allToolsIndices.resize(instance.n_tools);
    std::iota(allToolsIndices.begin(), allToolsIndices.end(), 0);
}

void RunOptimization::extractAllJobs() {
    allJobsIndices.resize(instance.n_jobs);
    std::iota(allJobsIndices.begin(), allJobsIndices.end(), 0);
}

void RunOptimization::generateCombinations(int offset, int k, ToolSet currentCombination, 
                                           ToolCombinationMap& result) {
    if (k == 0) {
        result[currentCombination] = true;
        return;
    }

    for (size_t i = offset; i <= allToolsIndices.size() - k; ++i) {
        currentCombination.push_back(allToolsIndices[i]);
        generateCombinations(i + 1, k - 1, currentCombination, result);
        currentCombination.pop_back();
    }
}



void RunOptimization::run_optimization() {
    extractAllTools();
    extractAllJobs();

    unsigned int k = instance.capacity;
    if (k == 0 || k > allToolsIndices.size()) return;

    toolCombinations.clear();
    ToolSet emptySet;
    generateCombinations(0, k, emptySet, toolCombinations);

    // Mostra quantas combinações foram geradas
    std::cout << "Total de combinações geradas: " << toolCombinations.size() << std::endl;
}

void RunOptimization::solveSetCover() {
    chosenCombinations.clear();
    try {
        IloEnv env;
        IloModel model(env);
        const std::vector<int>& jobs = allJobsIndices;

        IloBoolVarArray x(env, toolCombinations.size());
        std::vector<ToolSet> comboList;
        for (const auto& pair : toolCombinations) comboList.push_back(pair.first);

        // Restrição: cada job deve estar coberto
        for (int j : jobs) {
            IloExpr expr(env);
            const std::vector<int>& tools_j = instance.getToolsOfJob(j);

            for (size_t c = 0; c < comboList.size(); ++c) {
                const ToolSet& C = comboList[c];
                bool covers = true;
                for (int t : tools_j) {
                    if (std::find(C.begin(), C.end(), t) == C.end()) {
                        covers = false;
                        break;
                    }
                }
                if (covers) expr += x[c];
            }
            model.add(expr >= 1);
            expr.end();
        }

        // Função objetivo
        IloExpr obj(env);
        for (size_t c = 0; c < comboList.size(); ++c) obj += x[c];
        model.add(IloMinimize(env, obj));
        obj.end();

        IloCplex cplex(model);
        cplex.setOut(env.getNullStream());


        std::ofstream logfile("cplex_log.txt");
        if (!logfile.is_open()) {
            std::cerr << "Não foi possível criar o arquivo de log." << std::endl;
        } else {
            cplex.setOut(logfile); // envia todo o log do CPLEX para o arquivo
        }

        if (!cplex.solve()) {
            std::cerr << "Falha ao encontrar solução." << std::endl;
            env.end();
            return;
        }

        // Armazena combinações escolhidas
        for (size_t c = 0; c < comboList.size(); ++c) {
            if (cplex.getValue(x[c]) > 0.5) chosenCombinations.push_back(comboList[c]);
        }

        std::cout << "Min Set Cover: " << chosenCombinations.size() << " combinações escolhidas." << std::endl;
        env.end();
    } catch (IloException& e) {
        std::cerr << "Erro CPLEX: " << e << std::endl;
    }
}
