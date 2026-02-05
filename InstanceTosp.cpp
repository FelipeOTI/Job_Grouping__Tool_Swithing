#include "InstanceTosp.hpp"

void InstanceTosp::setCapacity(unsigned int i){
    capacity = i;
} 

bool InstanceTosp::load(const std::string& filename) {
    int max_tool = 0;

    std::ifstream file(filename);
    if (!file.is_open()) {
        std::cerr << "Erro: não foi possível abrir o arquivo " << filename << std::endl;
        return false;
    }

    std::string line;
    unsigned int last_job_id = -1;
    while (getline(file, line)) {
        if (line.empty()) continue;

        // Remove espaços
        line.erase(std::remove_if(line.begin(), line.end(), ::isspace), line.end());

        // Procura ':' e '#'
        size_t colonPos = line.find(':');
        size_t hashPos  = line.find('#');

        if (colonPos == std::string::npos || hashPos == std::string::npos) {
            std::cerr << "Aviso: linha inválida -> " << line << std::endl;
            continue;
        }

        // Extrai ID do job
        int jobId = stoi(line.substr(0, colonPos));
        last_job_id = jobId;
        // Extrai lista de ferramentas
        std::string toolList = line.substr(colonPos + 1, hashPos - colonPos - 1);

        std::vector<int> tools;
        std::stringstream ss(toolList);
        std::string tool;

        while (getline(ss, tool, ',')) {
            if (!tool.empty()) {
                tools.push_back(stoi(tool));
                if (max_tool < stoi(tool)){
                    max_tool = stoi(tool);
                } 

            } 
        }

        // Salva no dicionário
        jobsTools[jobId] = tools;

        
    }
    n_jobs = last_job_id + 1;
    n_tools = max_tool + 1;

    return true;
}

const std::vector<int>& InstanceTosp::getToolsOfJob(int jobId) const {
    return jobsTools.at(jobId);
}

void InstanceTosp::print() const {
    std::cout << "Capacity : " << capacity << std::endl;

    for (const auto& entry : jobsTools) {
        std::cout << "Job " << entry.first << " -> Tools: ";
        for (int t : entry.second) {
            std::cout << t << " ";
        }
        std::cout << std::endl;
    }
}

const std::map<int, std::vector<int>>& InstanceTosp::getJobsTools() const {
    return jobsTools;
}
