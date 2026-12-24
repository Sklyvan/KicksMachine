# For Joan

Actions that need your administrator rights, credentials or ears. Everything else continues without you.

## 1. Install the C++ toolchain (admin, unblocks local C++ builds): DONE

Done on 2026-12-02: Build Tools 2022 17.14 (MSVC 19.44). `.\scripts\build.ps1 -Config Release` builds the VST3 and the standalone app locally. Kept for reference, the command was (elevated PowerShell):

```powershell
winget install --id Microsoft.VisualStudio.2022.BuildTools --exact --override "--quiet --wait --norestart --add Microsoft.VisualStudio.Workload.VCTools --add Microsoft.VisualStudio.Component.VC.Tools.x86.x64 --add Microsoft.VisualStudio.Component.Windows11SDK.26100 --add Microsoft.VisualStudio.Component.VC.CMake.Project --includeRecommended"
```

Then, in a normal PowerShell in the repo: `.\scripts\init.ps1`. Until this is done, C++ is built and tested only in GitHub Actions.

## 2. Install the plugin into Live (admin, after each build)

```powershell
# elevated PowerShell, from the repo root. The bypass applies to this one process only.
powershell -ExecutionPolicy Bypass -File .\scripts\install_vst3.ps1
# or, without a local build, from the zip downloaded from a CI run or a release:
powershell -ExecutionPolicy Bypass -File .\scripts\install_vst3.ps1 -Source "$HOME\Downloads\KicksMachine-vst3-windows.zip"
```

To allow local scripts permanently for your user only: `Set-ExecutionPolicy -Scope CurrentUser RemoteSigned`.

Then in Live: Preferences, Plug-Ins, enable "Use VST3 Plug-in System Folders", click "Rescan".

After installing, the manual checks to run in Live are in [docs/03_ableton_checklist.md](03_ableton_checklist.md); they never block progress.

## 3. Signing secrets (optional, releases publish unsigned until then)

Add as GitHub encrypted secrets (Settings, Secrets and variables, Actions). Never paste them anywhere else.

| Secret | Used for |
|---|---|
| `APPLE_DEVELOPER_ID_APP_CERT_P12_BASE64`, `APPLE_DEVELOPER_ID_APP_CERT_PASSWORD` | codesign of the `.vst3` bundle |
| `APPLE_DEVELOPER_ID_INSTALLER_CERT_P12_BASE64`, `APPLE_DEVELOPER_ID_INSTALLER_CERT_PASSWORD` | productsign of the `.pkg` |
| `APPLE_NOTARY_APPLE_ID`, `APPLE_NOTARY_TEAM_ID`, `APPLE_NOTARY_APP_PASSWORD` | notarytool |
| `AZURE_TENANT_ID`, `AZURE_CLIENT_ID`, `AZURE_CLIENT_SECRET`, `AZURE_SIGNING_ENDPOINT`, `AZURE_SIGNING_ACCOUNT`, `AZURE_SIGNING_PROFILE` | Windows signing via Azure Artifact Signing |
| alternative: `SIGNPATH_API_TOKEN`, `SIGNPATH_ORGANIZATION_ID` | SignPath OSS programme (check eligibility first) |

## 4. Listening

You review by ear after the build is done. Start with `docs/LISTENING_TODO.md` (worst-matching presets first) and the A/B packs in `renders/ab/`.

## 5. Mascot artwork

The pineapple-banana mascot is a vector placeholder in `plugin/Resources/mascot.svg`. Replace that one file with the real artwork (SVG preferred, same name).

## 6. FYI, no action: stacked saturators have a lower maximum drive (D-190, tightened by D-210 to D-214)

When a sound chain puts two distortion stages in one oversampled block, the engine accepts that chain only in a narrower set of cases than before. In software terms: the validator `checkLayout()` got stricter, and a chain it rejects is either refused or has its drive knobs capped until it passes. A stage "counts" only when it is actually distorting (a clipper that never clips is transparent and does not count), and a stage alone in its block is not affected by any of this.

- Two stages that both distort: allowed only when both are plain saturators (curves that only flatten the signal: hard clip, tanh, cubic, overdrive, atan, algebraic, the waveshaper curves, diode, half-sine, inflator), up to an effective drive of 3.25 (about +10 dB) each. The effective drive is drive knob x the steepest slope of the curve, and each stage is judged as if a full-scale signal reached it, so a quiet first stage no longer buys the second one extra drive. An overdrive curve (4 times steeper at zero) reaches the limit at a drive knob of about 0.8.
- A wavefolder, a sine fold, a bitcrusher or a hand-drawn curve cannot share a block with a second distorting stage at all. Their aliasing does not depend on the drive in a way the validator can bound: measured chains of this kind read as bad as -31 dBFS against the -80 dBFS limit while the previous rule accepted them. Each of them still works alone in its block.
- Two hard-cornered clippers (hard clip, the waveshaper's hard-clip curve, the inflator below 100 % effect) cannot both distort in one block. One of them next to a smooth saturator is fine.
- Both stages must run the offline (reference) anti-aliasing at its second order. A stage pinned to a lower order, for example one inside a feedback loop, cannot be paired.
- Three or more distorting stages in one block: not allowed (unchanged since D-190).

Why: every accepted chain must pass two hard requirements at once. Quality: aliasing in the kick band at least 3 dB under the -80 dBFS limit (worst accepted chain now -90.6 dBFS, measured over about 30,000 probe points and more than 600 points that run in CI). Speed: an offline 2 s kick render must fit the 120 ms share of the 150 ms budget (the costliest accepted chain measured reads 111 ms on a nearly idle machine). The old allowance for heavier chains needed 16x oversampling, which costs 148 to 217 ms per kick, over that budget.

If you later decide the offline render budget can be larger (for example 250 ms instead of 150 ms per 2 s kick), heavier stacked chains could come back with 16x oversampling. That is a budget decision for you; nothing is needed now.
## 7. Quiet machine for a reference benchmark run (optional, when asked)

The live CPU gate (5% of one core, `docs/BLOCKERS.md` P3-DSP-021/022) needs a quiet reference machine for a verdict (no other process above about 2% of a core). During the round-5 measurements a background desktop utility held about one core. Before a reference benchmark run, close background applications that use CPU (check Task Manager, sorted by CPU) and restart them afterwards. Agents never stop your processes themselves.

Also waiting for this machine: the first-sound engine benchmarks (`docs/PROGRESS.md` holds only readings from a shared cloud VM). In a PowerShell in the repo, on `main` after PR #71 is merged:

```powershell
.\scripts\build.ps1 -Config Release -DspOnly -Bench
.\build\bench\km_bench.exe --benchmark_filter=BM_Engine --benchmark_repetitions=20
```

Send back the text it prints. The limits, for blocks at 48 kHz: 133 us for 128 samples, 66.7 us for 64 samples, 1.0 us idle.

### Speed of the presets, one command (P4-PRF-001)

This plays every bundled preset the way a host does and measures the computing time of each block, for first hits (live), repeated hits (cached) and silence (idle). It decides whether the plugin keeps its CPU limits, and only this machine can decide it. Close other applications first. In a PowerShell in the repo:

```powershell
.\scripts\bench.ps1 -HostSimulator
```

It builds, runs for a few minutes without printing much, and ends with a table. Send back that table. "over" behind a line means the figure is above its limit; that is a result, not an error. "unsteady" means the figure moved a lot between repetitions: something else was probably running, so please run it once more. The raw figures are in `build\bench.json`.

## 8. Repository creation (record, no action)

The GitHub repository already exists. For the record, it was created as a public repository with `main` as the default branch (replace `OWNER` with the GitHub account or organisation; needs `gh auth login` first):

```powershell
git branch -M main
gh repo create OWNER/KicksMachine --public --source . --remote origin --push
```

## 9. No crash dialogs at all (optional, one time)

The test suites, the stop hook and `scripts/test.ps1` already stop crashing test processes from opening dialogs (D-400). A test binary started by hand from another shell can still be shown a Windows Error Reporting window if it dies before its own code runs. To turn those windows off for every program of your Windows user (crash reports are still logged in Event Viewer and Reliability Monitor), you may run:

```powershell
reg add "HKCU\Software\Microsoft\Windows\Windows Error Reporting" /v DontShowUI /t REG_DWORD /d 1 /f
```

To undo it:

```powershell
reg delete "HKCU\Software\Microsoft\Windows\Windows Error Reporting" /v DontShowUI /f
```

This does not cover the "System Error" box for a missing DLL, which is not part of Windows Error Reporting. For that reason the portable clang builds of `km_tests`, `km_tests_refmath` and `render_cli` need no toolchain DLL; the benchmark binaries (`km_bench`, `km_instr`) still do.
