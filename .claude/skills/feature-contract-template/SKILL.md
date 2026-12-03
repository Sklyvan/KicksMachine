---
name: feature-contract-template
description: Template for a sprint contract in docs/contracts/<feature-id>.md and the per-feature workflow. Use when planning, testing or evaluating a feature.
---
# Feature contract template

```markdown
# <feature-id>: <short title>

## Scope
- In: ...
- Out: ...

## Acceptance tests (write first, must fail before implementation)
| Test | File | Threshold |
|---|---|---|

## Budgets
CPU, memory, latency numbers from BRIEF 9b that apply.

## Constraints
Real-time, anti-aliasing, determinism, privacy constraints that apply.

## Risks and decisions
Anything decided here also goes into docs/DECISIONS.md.
```

## Workflow per feature
1. planner writes the contract.
2. test-engineer writes failing tests (worktree branch).
3. dsp-engineer / plugin-engineer / analysis-scientist implements on the same branch.
4. dsp-architect-reviewer reviews DSP and audio-thread diffs.
5. Push the branch, open a PR, CI green.
6. evaluator (fresh context) runs the contract and flips `passes`.
7. Orchestrator merges, updates docs/PROGRESS.md.

Never delete features or weaken acceptance text; add new features instead.
