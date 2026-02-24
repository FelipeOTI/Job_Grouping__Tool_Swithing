#!/bin/bash

set -e  # if error

############################################
# Paths
############################################

SCIP_RELEASE_PATH="/home/local.isima.fr/fsotiai/shared/Project_Tool_Switching/SCIP/lib/cmake/scip"
SCIP_DEBUG_PATH="/home/local.isima.fr/fsotiai/shared/Project_Tool_Switching/SCIP_DEBUG/lib/cmake/scip"

############################################
# Build DEBUG
############################################

echo "========================================"
echo "Building tool_switching DEBUG"
echo "========================================"

rm -rf build_debug
mkdir build_debug
cd build_debug

cmake .. \
  -DCMAKE_BUILD_TYPE=Debug \
  -DSCIP_DIR=$SCIP_DEBUG_PATH

make -j

cd ..

############################################
# Build RELEASE
############################################

echo "========================================"
echo "Building tool_switching RELEASE"
echo "========================================"

rm -rf build_release
mkdir build_release
cd build_release

cmake .. \
  -DCMAKE_BUILD_TYPE=Release \
  -DSCIP_DIR=$SCIP_RELEASE_PATH

make -j

cd ..

echo "========================================"
echo "All builds completed successfully"
echo "========================================"
