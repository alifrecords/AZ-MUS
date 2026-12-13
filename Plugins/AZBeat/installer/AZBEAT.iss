; AZ BEAT — Windows o'rnatuvchisi (Inno Setup 6): VST3 + Standalone
#ifndef AppVer
  #define AppVer "1.0.0"
#endif
#define Root "..\build\AZBEAT_artefacts\Release"

[Setup]
AppId={{7B3C2A91-5E44-4C1F-9A0D-0A2B3E4F5061}
AppName=AZ BEAT
AppVersion={#AppVer}
AppPublisher=Azimxodjayev Music
DefaultDirName={autopf}\Azimxodjayev Music\AZ BEAT
DefaultGroupName=AZ BEAT
OutputBaseFilename=AZ-BEAT-{#AppVer}-Setup
SetupIconFile=..\..\..\Resources\icon.ico
UninstallDisplayIcon={app}\AZ BEAT.exe
Compression=lzma2/ultra
SolidCompression=yes
ArchitecturesInstallIn64BitMode=x64compatible
ArchitecturesAllowed=x64compatible
PrivilegesRequired=admin
WizardStyle=modern
DisableDirPage=no

[Components]
Name: "vst3"; Description: "VST3 plagin (Cubase, Ableton, FL Studio, Studio One, Reaper...)"; Types: full compact custom; Flags: fixed
Name: "standalone"; Description: "Alohida dastur (DAW'siz ishlatish)"; Types: full

[Files]
Source: "{#Root}\VST3\AZ BEAT.vst3\*"; DestDir: "{commoncf64}\VST3\AZ BEAT.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#Root}\Standalone\AZ BEAT.exe"; DestDir: "{app}"; Components: standalone; Flags: ignoreversion

[Icons]
Name: "{group}\AZ BEAT"; Filename: "{app}\AZ BEAT.exe"; Components: standalone
