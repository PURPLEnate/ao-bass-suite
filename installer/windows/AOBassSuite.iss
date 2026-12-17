; One-click Windows installer for the AO Bass Suite VST3 (Reaper, Cubase, Studio One, etc.)
#define AppName "AO Bass Suite"
#define AppVersion "1.1.0"

[Setup]
AppId={{6F1C2A7E-4B7D-4E35-9A8C-AB0A55E1A0B1}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher=Nert's Plugins
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableReadyPage=yes
DisableWelcomePage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
OutputDir=..\..\dist
OutputBaseFilename=AO Bass Suite Setup
Compression=lzma2
SolidCompression=yes
UninstallDisplayName={#AppName}
WizardStyle=modern

[Files]
Source: "..\..\build\AOBassDrive_artefacts\Release\VST3\AO Bass Suite.vst3\*"; DestDir: "{commoncf64}\VST3\AO Bass Suite.vst3"; Flags: recursesubdirs createallsubdirs ignoreversion

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\AO Bass Suite.vst3"

[Messages]
FinishedLabel=AO Bass Suite is installed. Open Reaper: it finds new plug-ins on start-up (or use Options > Preferences > Plug-ins > VST > Re-scan). Look for "AO Bass Suite (Nert's Plugins)".
