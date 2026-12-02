; Inno Setup script: installs KicksMachine.vst3 into %CommonProgramFiles%\VST3.
; Built by release.yml: ISCC /DAppVersion=x.y.z /DSourceBundle=<path to .vst3> /Odist KicksMachine.iss

#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef SourceBundle
  #error SourceBundle must point to the built KicksMachine.vst3 folder
#endif

[Setup]
AppId={{6B0E5A0C-3F7B-4C55-9E57-4B1C9F0D7A21}
AppName=KicksMachine
AppVersion={#AppVersion}
AppPublisher=Sklyvan
AppPublisherURL=https://github.com/Sklyvan/KicksMachine
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
OutputBaseFilename=KicksMachine-{#AppVersion}-windows-setup
LicenseFile=..\..\LICENSE
Compression=lzma2
SolidCompression=yes
Uninstallable=yes

[Files]
Source: "{#SourceBundle}\*"; DestDir: "{commoncf64}\VST3\KicksMachine.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[Messages]
FinishedLabel=KicksMachine was installed. Rescan plug-ins in your DAW (Ableton Live: Preferences, Plug-Ins, Rescan).
