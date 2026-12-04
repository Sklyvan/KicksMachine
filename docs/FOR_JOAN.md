# For Joan

Actions that need your administrator rights, credentials or ears. Everything else continues without you.

## 1. Install the C++ toolchain (admin, unblocks local C++ builds)

Run in an elevated PowerShell (Run as administrator):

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

## 6. Quiet machine for a reference benchmark run (optional, when asked)

The live CPU gate (5% of one core, `docs/BLOCKERS.md` P3-DSP-021/022) needs a quiet reference machine for a verdict (no other process above about 2% of a core). During the round-5 measurements a background desktop utility held about one core. Before a reference benchmark run, close background applications that use CPU (check Task Manager, sorted by CPU) and restart them afterwards. Agents never stop your processes themselves.
