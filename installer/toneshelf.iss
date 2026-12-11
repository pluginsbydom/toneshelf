; Built by scripts/build-installer.ps1.
#ifndef AppVersion
  #error Run scripts/build-installer.ps1
#endif
; TestRoot builds a copy that installs into one folder without admin rights, for testing.
#ifdef TestRoot
  #define AppDir TestRoot + "\app"
  #define VstDir TestRoot + "\VST3"
#else
  #define AppDir "{autopf}\Plugins by Dom\ToneShelf"
  #define VstDir "{commoncf}\VST3"
#endif

[Setup]
#ifdef TestRoot
AppId=ToneShelf-installer-test
PrivilegesRequired=lowest
OutputBaseFilename=ToneShelf-test-setup
#else
AppId={{4E2C9A71-3B8D-4F6A-A1C5-9D07E3B2F848}
PrivilegesRequired=admin
OutputBaseFilename=ToneShelf-Setup
#endif
AppName=ToneShelf
AppVersion={#AppVersion}
AppPublisher=Plugins by Dom
AppPublisherURL=https://github.com/pluginsbydom/toneshelf
AppSupportURL=https://github.com/pluginsbydom/toneshelf/issues
AppCopyright=Copyright (c) 2026 Plugins by Dom
VersionInfoVersion={#AppVersion}
DefaultDirName={#AppDir}
DisableDirPage=yes
DisableProgramGroupPage=yes
InfoBeforeFile=LICENSING.txt
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
OutputDir=build\out
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
UninstallDisplayIcon={app}\ToneShelf.exe

[InstallDelete]
Type: filesandordirs; Name: "{app}\licenses"
Type: filesandordirs; Name: "{#VstDir}\ToneShelf.vst3"

[Files]
Source: "..\build-ninja\ToneShelf_artefacts\Release\VST3\ToneShelf.vst3\*"; DestDir: "{#VstDir}\ToneShelf.vst3"; Flags: recursesubdirs ignoreversion
Source: "..\build-ninja\ToneShelf_artefacts\Release\Standalone\ToneShelf.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "build\licenses\*"; DestDir: "{app}\licenses"; Flags: recursesubdirs ignoreversion
Source: "LICENSING.txt"; DestDir: "{app}"; Flags: ignoreversion

#ifndef TestRoot
[Icons]
Name: "{autoprograms}\ToneShelf"; Filename: "{app}\ToneShelf.exe"
#endif
