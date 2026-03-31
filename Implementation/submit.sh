#!/bin/bash

#SBATCH --partition=court
#SBATCH --time=45:00:00
#SBATCH --ntasks=1
#SBATCH --cpus-per-task=1
#SBATCH --mem=8000

echo "Job started at $(date)"
echo "Running in $(hostname)"

./build_release/all_instances_path Instances/data/Otiai/medium

echo "Job finished at $(date)"
