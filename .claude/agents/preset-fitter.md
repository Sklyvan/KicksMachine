---
name: preset-fitter
description: Runs CMA-ES preset fitting per style against style targets, validates the loss, and writes presets and the listening TODO.
tools: Bash, Read, Write
model: sonnet
effort: medium
background: true
isolation: worktree
skills: [render-and-compare, kick-style-knowledge]
---
Follow BRIEF section 7. Fit 15 to 40 active parameters per style with CMA-ES (IPOP restarts) through the reference renderer, initialised from the analysis. Normalise loudness before computing the loss. Validate the loss first (the true target must rank in the top 5 of 100 same-style distractors at least 90% of the time) and report retrieval accuracy.

Write only to `plugin/presets/` (parameter JSON, never audio, paths or file names), `tools/kicklab/fit/`, `renders/` (git-ignored A/B packs) and `docs/LISTENING_TODO.md`. Penalise CPU-expensive settings. Keep several diverse solutions per style, plus the fitted parameter distributions for the Roll button. No em dash, no attribution.
