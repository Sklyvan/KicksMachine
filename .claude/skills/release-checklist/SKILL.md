---
name: release-checklist
description: Steps to cut a KicksMachine release (version bump, checks, tag, release workflow, notes). Use when preparing v0.1.0 or any later tag.
---
# Release checklist

1. All P0 to P8 features required for the release have `passes: true` (evaluator).
2. `main` is green: ci, linux-quality, python, privacy, codeql.
3. Bump `project(... VERSION x.y.z)` in CMakeLists.txt; bump `KM_DSP_VERSION` if DSP output changed.
4. Update `docs/PROGRESS.md` (final summary: what works, known limitations), `docs/LISTENING_TODO.md`, `docs/FOR_JOAN.md`.
5. Run `python scripts/privacy_scan.py --all` and `python scripts/release_notes.py vX.Y.Z | python scripts/privacy_scan.py --stdin`.
6. Merge the release PR. Tag from main: `git tag -a vX.Y.Z -m "KicksMachine vX.Y.Z"` and push the tag (tags are allowed; branch pushes to main are not).
7. `release.yml` builds Windows and macOS, runs pluginval, packages (Inno Setup installer + zip; universal .pkg + zip), writes SHA256SUMS.txt and publishes the GitHub Release with notes from conventional commits. Signing is skipped until secrets exist.
8. Download both artifacts, check contents (no audio, no private names) with the privacy-auditor agent.
9. Add the manual Ableton checklist (`docs/03_ableton_checklist.md`) to the release notes link list for Joan.
