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

## 6. FYI, no action: stacked saturators have a lower maximum drive (D-190)

When a sound chain puts two saturators (distortion stages) in one oversampled block, the engine now accepts that chain only up to a lower drive than before. In software terms: the validator `checkLayout()` got stricter, and a chain it rejects is either refused or has its drive knobs capped until it passes.

- Two saturators: allowed up to an effective drive of 3.25 (about +10 dB), measured as input level x drive x the steepest slope of the curve. Before: up to 10.2 on the nominal drive. An overdrive curve (4 times steeper at zero) now reaches the limit at a drive knob of about 0.8.
- Three or more saturators in one block: no longer allowed (before: up to 4.65 for three, 3.15 for four).
- Two bitcrushers in one block: no longer allowed (their steps produce audible aliasing at any drive).

Why: every accepted chain must pass two hard requirements at once. Quality: aliasing in the kick band at least 3 dB under the -80 dBFS limit (worst accepted chain now -85.5 dBFS). Speed: an offline 2 s kick render must fit the 120 ms share of the 150 ms budget (worst accepted chain now 112.3 ms, four groups). The old allowance for heavier chains needed 16x oversampling, which costs 148 to 217 ms per kick, over that budget.

If you later decide the offline render budget can be larger (for example 250 ms instead of 150 ms per 2 s kick), heavier stacked chains could come back with 16x oversampling. That is a budget decision for you; nothing is needed now.
