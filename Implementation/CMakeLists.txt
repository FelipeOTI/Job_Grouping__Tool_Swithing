cmake_minimum_required(VERSION 3.11)

project(tool_switching CXX)

# ===============================
# Set C++ standard
# ===============================
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ===============================
# CPLEX configuration
# ===============================
set(CPLEX_INSTALL_DIR "/opt/ibm/ILOG/CPLEX_Studio1210")

set(CPLEX_INCLUDE_DIR
    ${CPLEX_INSTALL_DIR}/cplex/include
)

set(CONCERT_INCLUDE_DIR
    ${CPLEX_INSTALL_DIR}/concert/include
)

set(CPLEX_LIBRARY_DIR
    ${CPLEX_INSTALL_DIR}/cplex/lib/x86-64_linux/static_pic
)

set(CONCERT_LIBRARY_DIR
    ${CPLEX_INSTALL_DIR}/concert/lib/x86-64_linux/static_pic
)

# ===============================
# CPLEX configuration
# ===============================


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
    src/RunOptimizationJans.cpp
    src/vardata_tosp.cpp
    src/ConsHandlerRF_Job.cpp
    src/BranchruleRF_Jobs.cpp
    src/RunOptimizationJansCplex.cpp
)

target_compile_definitions(tool_switching PRIVATE IL_STD)

# ===============================
# Include directories
# ===============================
target_include_directories(tool_switching PRIVATE
    ${SCIP_INCLUDE_DIRS}
    ${CMAKE_SOURCE_DIR}/include
    ${CPLEX_INCLUDE_DIR}
    ${CONCERT_INCLUDE_DIR}
)

# ===============================
# Link SCIP libraries
# ===============================
target_link_libraries(tool_switching
    ${SCIP_LIBRARIES}
    ${CPLEX_LIBRARY_DIR}/libilocplex.a
    ${CPLEX_LIBRARY_DIR}/libcplex.a
    ${CONCERT_LIBRARY_DIR}/libconcert.a
    pthread
    dl
    m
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
    src/RunOptimizationScip.cpp
    src/InstanceTosp.cpp
    src/pricer_Tops.cpp
    src/pricerTosp_BranchAndBound.cpp
    src/vardata_tosp.cpp
    src/ConsHandlerRF_Job.cpp
    src/BranchruleRF_Jobs.cpp
    src/RunOptimizationJansCplex.cpp
    src/RunOptimizationJans.cpp
)

target_compile_definitions(run_pricing_analysis PRIVATE IL_STD)


target_include_directories(run_pricing_analysis PRIVATE
    ${SCIP_INCLUDE_DIRS}
    ${CMAKE_SOURCE_DIR}/include
    ${CPLEX_INCLUDE_DIR}
    ${CONCERT_INCLUDE_DIR}
)

target_link_libraries(run_pricing_analysis
    ${SCIP_LIBRARIES}
    ${CPLEX_LIBRARY_DIR}/libilocplex.a
    ${CPLEX_LIBRARY_DIR}/libcplex.a
    ${CONCERT_LIBRARY_DIR}/libconcert.a
    pthread
    dl
    m
)

target_compile_options(tool_switching PRIVATE -Wno-ignored-attributes)
target_compile_options(run_pricing_analysis PRIVATE -Wno-ignored-attributes)

# ===============================
# Run multiple instances executable
# ===============================

add_executable(all_instances_path
    src/main_multiple_instances.cpp
    src/InstanceTosp.cpp
    src/RunOptimizationScip.cpp
    src/pricer_Tops.cpp
    src/pricerTosp_BranchAndBound.cpp
    src/RunOptimizationJans.cpp
    src/vardata_tosp.cpp
    src/ConsHandlerRF_Job.cpp
    src/BranchruleRF_Jobs.cpp
    src/RunOptimizationJansCplex.cpp
)

target_compile_definitions(all_instances_path PRIVATE IL_STD)

target_include_directories(all_instances_path PRIVATE
    ${SCIP_INCLUDE_DIRS}
    ${CMAKE_SOURCE_DIR}/include
    ${CPLEX_INCLUDE_DIR}
    ${CONCERT_INCLUDE_DIR}
)

target_link_libraries(all_instances_path
    ${SCIP_LIBRARIES}
    ${CPLEX_LIBRARY_DIR}/libilocplex.a
    ${CPLEX_LIBRARY_DIR}/libcplex.a
    ${CONCERT_LIBRARY_DIR}/libconcert.a
    pthread
    dl
    m
)

target_compile_options(all_instances_path PRIVATE -Wno-ignored-attributes)
