# OPTIMIZATION.md

## 1. Principle

Performance optimization is an experimental process, not guesswork.

Never change code merely because it appears faster.

Every optimization must have:

**Measurement → Bottleneck → Hypothesis → Change → Measurement → Decision**

## 2. Baseline

Before modifying performance-critical code, record:

* Hardware
* OS/kernel/runtime/compiler version when relevant
* Build configuration
* Workload
* Input/data size
* Number of runs
* Relevant metrics

At minimum measure the metric being optimized.

Examples:

* CPU usage/time
* Wall-clock latency
* Throughput
* Memory usage
* Allocations
* I/O
* GPU utilization
* Frame time/FPS

Keep the workload identical between baseline and optimized versions.

## 3. Find the Bottleneck

Use appropriate measurement tools before changing code:

* Profiler
* Benchmark
* Tracing
* Hardware performance counters
* Application instrumentation

Do not optimize code that has not been shown to matter.

Record the observed bottleneck and its measured contribution.

## 4. Hypothesis

Before implementing a change, state:

```text
Observation:
[What measurement shows]

Hypothesis:
[Why this specific change should improve it]

Expected effect:
[What metric should improve and approximately how]
```

If the expected effect cannot be measured, reconsider the optimization.

## 5. Change

Make the smallest change capable of testing the hypothesis.

Avoid combining unrelated optimizations in one experiment.

Preserve correctness and existing behavior.

## 6. Measurement

Run the same workload using the same environment and measurement procedure.

Use multiple runs when results are noisy.

Record:

```text
Metric:
Baseline:
Optimized:
Absolute change:
Percentage change:
Runs:
Variation:
```

For noisy workloads, use appropriate statistical comparison rather than relying on a single run.

## 7. Decision

### KEEP

Keep the change only when:

* Correctness is preserved.
* The measured target metric improves.
* The improvement is reproducible.
* The complexity/regression cost is justified.

### REJECT

Reject or revert when:

* The target metric does not improve.
* Improvement is within measurement noise.
* Another important metric regresses without justification.
* Correctness changes unexpectedly.
* Complexity increases without sufficient measurable benefit.

## 8. Optimization Record

For every significant optimization, record:

```text
Date:
Target:
Workload:

Observation:

Hypothesis:

Change:

Baseline:
Result:

Difference:

Correctness:
Decision:
```

## 9. Rules Against Optimization Drift

Never:

* Optimize without a baseline.
* Optimize without identifying a bottleneck.
* Claim improvement without measurement.
* Change multiple unrelated variables and attribute the result to one change.
* Continue an optimization after evidence shows it is ineffective.
* Sacrifice correctness for an unmeasured performance benefit.
* Expand the optimization into unrelated refactoring.

When evidence contradicts the hypothesis:

**Stop → Revert if necessary → Record the result → Form a new hypothesis.**
