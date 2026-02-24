cmake_minimum_required(VERSION 3.11)

project(tool_switching CXX)

# ===============================
# Set C++ standard
# ===============================
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ===============================
# Manually set SCIP path
# Replace with your SCIP installation directory
# ===============================
#set(cmakepath "/home/local.isima.fr/fsotiai/shared/Project_Tool_Switching/SCIP/lib/cmake/scip")

# Tell CMake where to search for SCIPConfig.cmake
#set(SCIP_DIR ${cmakepath})

# ===============================
# Find SCIP
# ===============================
find_package(SCIP REQUIRED)

# Print what was found
message(STATUS "SCIP include dirs: ${SCIP_INCLUDE_DIRS}")
message(STATUS "SCIP libraries: ${SCIP_LIBRARIES}")

# ===============================
# Create executable
# ===============================
add_executable(tool_switching
    src/main.cpp
    src/InstanceTosp.cpp
    src/RunOptimizationScip.cpp
    src/pricer_Tops.cpp
    src/pricerTosp_BranchAndBound.cpp
)

# ===============================
# Include directories
# ===============================
target_include_directories(tool_switching PRIVATE
    ${SCIP_INCLUDE_DIRS}
    ${CMAKE_SOURCE_DIR}/include
)

# ===============================
# Link SCIP libraries
# ===============================
target_link_libraries(tool_switching
    ${SCIP_LIBRARIES}
)

# ===============================
# Optional: enable warnings
# ===============================
#target_compile_options(tool_switching PRIVATE -Wall -Wextra)


# ===============================
# Pricing analysis executable
# ===============================
add_executable(run_pricing_analysis
    src/pricing_analysis/run_pricing_analysis.cpp
    src/InstanceTosp.cpp
    src/pricer_Tops.cpp
    src/pricerTosp_BranchAndBound.cpp
)

target_include_directories(run_pricing_analysis PRIVATE
    ${SCIP_INCLUDE_DIRS}
    ${CMAKE_SOURCE_DIR}/include
)

target_link_libraries(run_pricing_analysis
    ${SCIP_LIBRARIES}
)