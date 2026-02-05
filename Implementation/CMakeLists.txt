cmake_minimum_required(VERSION 3.11)

project(tool_switching CXX)

# Encontra o SCIP instalado
find_package(SCIP REQUIRED)

# Inclui os headers do SCIP
include_directories(${SCIP_INCLUDE_DIRS}
                    ${CMAKE_SOURCE_DIR}/include
)

# Seu executável
add_executable(tool_switching
    src/main.cpp
    src/InstanceTosp.cpp
    src/RunOptimizationScip.cpp
)

# Linka contra as bibliotecas do SCIP
target_link_libraries(tool_switching
    ${SCIP_LIBRARIES}
)

# (Opcional) se estiver sendo construído dentro do build do SCIP
if( TARGET examples )
    add_dependencies(examples tool_switching)
endif()
