<div align="center">
  <img src="https://img.shields.io/badge/LingoDB--CSE-Common%20Sub--Join%20Optimization-111827?style=for-the-badge&logo=sqlite&logoColor=white" alt="LingoDB-CSE banner">
  <h1>LingoDB-CSE</h1>
  <p><strong>Common Sub-Join Elimination and HashMap Reuse for Multi-Query Optimization</strong></p>
  <p>
    <img src="https://img.shields.io/badge/status-research%20prototype-orange" alt="status">
    <img src="https://img.shields.io/badge/focus-multi--query%20optimization-0ea5e9" alt="focus">
    <img src="https://img.shields.io/badge/IR-RelAlg%20%2B%20SubOp-8b5cf6" alt="ir">
    <img src="https://img.shields.io/badge/Join%20CSE-up%20to%2097%25-22c55e" alt="join-cse">
    <img src="https://img.shields.io/badge/HashMap%20reuse-up%20to%2091%25-16a34a" alt="hashmap">
    <img src="https://img.shields.io/badge/batch%20execution-up%20to%2067%25-15803d" alt="batch">
  </p>
</div>

## Overview
This repository contains my undergraduate thesis implementation on top of LingoDB.
The work targets repeated Join computation in multi-query scenarios and introduces optimizations at both `RelAlg` and `SubOperator` levels.

Core idea:
- detect equivalent Join sub-expressions and reuse them;
- adjust build/probe roles to enable better hash sharing;
- reuse hash multi-map states instead of rebuilding;
- compile multiple SQL statements into one MLIR module to expose cross-query optimization opportunities.

## Thesis Context
- Thesis title: `Multi-Query Optimization via Common Sub-Join Reuse in Relational Compiled Databases`
- Thesis PDF: [undergraduate thesis](./%E6%AF%95%E4%B8%9A%E8%AE%BA%E6%96%87-%E4%BD%86%E5%AE%89%E6%B3%BD-20300246004-%E6%9C%80%E7%BB%88%E7%89%88.pdf)
- Completion date: `May 20, 2024`
- Baseline used in evaluation: LingoDB commit `eee8c78847b2377ddc8b84974585182a7bb67700`

## Case Study
The following four snapshots show how the optimizer rewrites plans in representative scenarios.

### Case 1: Common Join Reuse
Repeated join fragments are detected and merged to avoid redundant join work.

![Case 1 Optimization](images/Case1_Optimization.jpg)

### Case 2: Structural Simplification
Equivalent plan structures are normalized so downstream passes can apply stronger rewrites.

![Case 2 Optimization](images/Case2_Optimization.jpg)

### Case 3: HashMap Reuse
Hash build states are shared across compatible contexts, reducing repeated hash construction.

![Case 3 Optimization](images/Case3_Optimization.jpg)

### Case 4: Batch-Aware Optimization
Multiple statements in one module expose larger reuse opportunities than isolated execution.

![Case 4 Optimization](images/Case4_Optimization.jpg)

## Implementation Highlights
| Area | Contribution | Main files |
|---|---|---|
| RelAlg | Equivalent Join edge matching for CSE | `lib/RelAlg/Transforms/MatOpt/joinCSE.cpp`, `include/mlir/Dialect/RelAlg/Transforms/MatOpt/GraphMatcher.h` |
| RelAlg | Plan rebuild to realize Join reuse | `include/mlir/Dialect/RelAlg/Transforms/MatOpt/RebuildPlan.h` |
| RelAlg | Alias cleanup and column reference repair | `lib/RelAlg/Transforms/MatOpt/EraseAlias.cpp` |
| RelAlg | Build/probe role adjustment for hash reuse | `lib/RelAlg/Transforms/MatOpt/SwitchBuildProbe.cpp` |
| SubOperator | Hash multi-map reuse pass | `lib/SubOperator/Transforms/ReuseHashMultiMap.cpp` |
| Pipeline wiring | Inject new passes into optimization flow | `lib/RelAlg/Passes.cpp`, `lib/execution/Execution.cpp` |
| Multi-query input | Parse SQL file into multi-statement module | `lib/execution/Frontend.cpp` |

## Experimental Results
All numbers below come from Chapter 8 of the thesis.

### 1) Join CSE (single-query)
```mermaid
xychart-beta
    title "Join CSE Improvement (%)"
    x-axis ["1a", "1b", "1c", "2a", "2b"]
    y-axis "Improvement %" 0 --> 100
    bar [61, 66, 49, 97, 36]
```

| Case | Baseline (s) | Join CSE (s) | Improvement |
|---|---:|---:|---:|
| 1a | 3.32 | 1.31 | 61% |
| 1b | 6.03 | 2.10 | 66% |
| 1c | 14.68 | 7.50 | 49% |
| 2a | 0.22 | 0.007 | 97% |
| 2b | 17.50 | 11.30 | 36% |

### 2) HashMap Reuse (on top of Join CSE + aligned build side)
```mermaid
xychart-beta
    title "HashMap Reuse Improvement (%)"
    x-axis ["3a", "3b", "3c"]
    y-axis "Improvement %" 0 --> 100
    bar [58, 91, 89]
```

| Case | Baseline (s) | HashMap Reuse (s) | Improvement |
|---|---:|---:|---:|
| 3a | 2.60 | 1.11 | 58% |
| 3b | 36.96 | 3.45 | 91% |
| 3c | 38.74 | 4.49 | 89% |

### 3) Batch Execution + Join CSE
```mermaid
xychart-beta
    title "Batch Execution Improvement (%)"
    x-axis ["4a", "4b", "4c"]
    y-axis "Improvement %" 0 --> 100
    bar [59, 66, 67]
```

| Case | Baseline (s, sequential) | Optimized (s, batch) | Improvement |
|---|---:|---:|---:|
| 4a | 2.25 + 3.32 | 2.30 | 59% |
| 4b | 2.75 + 6.03 | 2.97 | 66% |
| 4c | 6.33 + 14.68 | 6.95 | 67% |

### Overall Gain Profile
```mermaid
pie showData
    title Average Improvement by Optimization Type
    "Join CSE" : 60
    "HashMap Reuse" : 79
    "Batch (Join CSE)" : 64
```

## Why This Matters
- The optimization is integrated as compiler passes, not a one-off executor hack.
- Reuse is done on hash structures, which avoids many extra materialization costs.
- Multi-statement compilation increases optimization visibility and can amplify gains.

## Try LingoDB
You can still use LingoDB via:
1. Hosted [SQL web interface](https://www.lingo-db.com/interface/)
2. Python package: `pip install lingodb`
3. [Docker image](https://github.com/lingo-db/lingo-db/pkgs/container/lingo-db)
4. Build from source: [official docs](https://www.lingo-db.com/docs/gettingstarted/install/#building-from-source)

## Documentation
Official documentation: [lingo-db docs](https://www.lingo-db.com/docs/)  
Docs repository: [github.com/lingo-db/docs](https://github.com/lingo-db/docs)
