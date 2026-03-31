# Project README

## Overview

This project provides tools and scripts for building and running optimization experiments, including pricing analysis and tool switching.

---

## Build

### `build_all.sh`

Compiles the entire project.

Before building, make sure to update the paths for **CPLEX** and **SCIP** in:

```
CMakeLists.txt
```

---

## Build Output

The builder generates two directories:

* `build_release` → optimized version for performance
* `build_debug` → debug version (used with a debug-compiled SCIP)

Use the debug build when you need to run or debug with SCIP in debug mode.

---

## Executables

### `run_pricing_analysis`

Runs pricing analysis by comparing:

* Binary Search Tree approach
* SCIP exact Branch-and-Bound

---

### `tool_switching`

Executes the tool switching algorithm.

---

### `all_instances_path`

Runs all instances from a given folder path containing input instances.

---

## Notes

* Ensure all dependencies (CPLEX, SCIP) are correctly installed and linked.
* Update paths in `CMakeLists.txt` before building.
* Use `build_debug` when debugging; otherwise prefer `build_release` for performance.
