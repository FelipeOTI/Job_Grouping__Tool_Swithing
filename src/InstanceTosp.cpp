#include "InstanceTosp.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>

namespace fs = std::filesystem;

void InstanceTosp::setCapacity(unsigned int c) {
    capacity = c;
}

bool InstanceTosp::loadFromPath(const std::string& pathStr)
{
    fs::path path(pathStr);

    // -------------------------------
    // Caso 1: path é um arquivo
    // -------------------------------
    if (fs::is_regular_file(path)) {
        std::cout << "Reading instance: " << path << std::endl;
        return loadFromFile(path.string());
    }

    // -------------------------------
    // Caso 2: path é diretório
    // -------------------------------
    if (!fs::is_directory(path)) {
        std::cerr << "Invalid path: " << pathStr << std::endl;
        return false;
    }

    // 2.a – procurar arquivos A1-* diretamente no diretório
    for (const auto& entry : fs::directory_iterator(path)) {
        if (!entry.is_regular_file()) continue;

        std::string fname = entry.path().filename().string();
        if (fname.rfind("A1-", 0) != 0) continue;

        std::cout << "Reading instance: " << entry.path() << std::endl;
        return loadFromFile(entry.path().string());
    }

    // 2.b – procurar recursivamente
    for (const auto& entry : fs::recursive_directory_iterator(path)) {
        if (!entry.is_regular_file()) continue;

        std::string fname = entry.path().filename().string();
        if (fname.rfind("A1-", 0) != 0) continue;

        std::cout << "Reading instance: " << entry.path() << std::endl;
        return loadFromFile(entry.path().string());
    }

    std::cerr << "Nenhuma instância válida encontrada em "
              << pathStr << std::endl;
    return false;
}


bool InstanceTosp::loadFromFile(const std::string& filename)
{
    std::ifstream in(filename);
    if (!in.is_open()) {
        std::cerr << "Erro ao abrir " << filename << std::endl;
        return false;
    }

    std::vector<int> raw_data;
    int value;
    while (in >> value) {
        raw_data.push_back(value);
    }

    if (raw_data.size() < 3) {
        std::cerr << "Arquivo inválido: " << filename << std::endl;
        return false;
    }

    n_jobs  = raw_data[0];
    n_tools = raw_data[1];
    capacity = raw_data[2];

    jobsTools.clear();
    toolsJobs.clear();

    for (int j = 1; j <= (int)n_jobs; ++j)
        jobsTools[j] = {};

    for (int t = 1; t <= (int)n_tools; ++t)
        toolsJobs[t] = {};

    for (int tool_idx = 0; tool_idx < (int)n_tools; ++tool_idx)
    {
        int tool = tool_idx + 1;

        for (int job_idx = 0; job_idx < (int)n_jobs; ++job_idx)
        {
            int job = job_idx + 1;
            int pos = 3 + tool_idx * n_jobs + job_idx;

            if (pos >= (int)raw_data.size()) {
                std::cerr << "Formato inválido em " << filename << std::endl;
                return false;
            }

            if (raw_data[pos] == 1) {
                jobsTools[job].push_back(tool);
                toolsJobs[tool].push_back(job);
            }
        }
    }
    job_Ntools_ti.clear();
    for (int j = 1; j <= (int)n_jobs; ++j)
    {
        job_Ntools_ti[j] = jobsTools[j].size();
    }

    return true;
}

void InstanceTosp::print() const {
    std::cout << "----------------------------------\n";
    std::cout << "Instance summary\n";
    std::cout << "Jobs     : " << n_jobs << "\n";
    std::cout << "Tools    : " << n_tools << "\n";
    std::cout << "Capacity : " << capacity << "\n";
    std::cout << "----------------------------------\n";

    for (int job = 1; job <= static_cast<int>(n_jobs); ++job) {

        auto it = jobsTools.find(job);
        if (it == jobsTools.end()) {
            std::cout << "Job " << job << " -> (no data)\n";
            continue;
        }

        std::cout << "Job " << job << " -> Tools: ";

        bool first = true;
        for (int tool : it->second) {
            if (tool <= 0) continue;   // 🔒 proteção contra lixo

            if (!first) std::cout << " ";
            std::cout << tool;
            first = false;
        }

        std::cout << "\n";
    }

    std::cout << "----------------------------------\n";
}
