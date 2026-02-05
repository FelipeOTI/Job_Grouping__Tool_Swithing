#ifndef INSTANCE_TOSP_HPP
#define INSTANCE_TOSP_HPP

#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <map>
#include <string>
#include <algorithm>

class InstanceTosp {
private:
    std::map<int, std::vector<int>> jobsTools;   // Job -> lista de ferramentas

public:

    unsigned int capacity;
    unsigned int n_jobs;
    unsigned int n_tools;

    void setCapacity(unsigned int i);

    // Carrega a instância do arquivo
    bool load(const std::string& filename);

    // Acessar tools de um job
    const std::vector<int>& getToolsOfJob(int jobId) const;

    // Imprimir toda a instância
    void print() const;

    // Retorna o dicionário completo
    const std::map<int, std::vector<int>>& getJobsTools() const;
};

#endif // INSTANCE_TOSP_HPP
