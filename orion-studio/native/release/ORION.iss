#ifndef Payload
  #error Payload required
#endif
#ifndef Output
  #error Output required
#endif
#ifndef ReleaseVersion
  #error ReleaseVersion required
#endif
[Setup]
AppId={{8E0379E4-69FA-4B6B-8943-291E1E021CD1}
AppName=ORION Studio
AppVersion={#ReleaseVersion}
AppVerName=ORION Studio {#ReleaseVersion}
AppPublisher=ORION
AppPublisherURL=https://github.com/butterfish1918-stack/butterfish1918.github.io
AppUpdatesURL=https://github.com/butterfish1918-stack/butterfish1918.github.io/releases
DefaultDirName={localappdata}\Programs\ORION Studio
DefaultGroupName=ORION Studio
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
WizardStyle=modern
Compression=lzma2
SolidCompression=yes
OutputDir={#Output}
OutputBaseFilename=ORION-Studio-{#ReleaseVersion}-Windows-x64-Setup
UninstallDisplayIcon={app}\Integrated\ORION.exe
UsePreviousAppDir=yes
DisableProgramGroupPage=yes
CloseApplications=yes
RestartApplications=no
SetupLogging=yes
[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; Flags: unchecked
[Files]
Source: "{#Payload}\Integrated\ORION.exe"; DestDir: "{app}\Integrated"; Flags: ignoreversion
Source: "{#Payload}\Standalone\ORION.exe"; DestDir: "{app}\Standalone"; Flags: ignoreversion
Source: "{#Payload}\*.md"; DestDir: "{app}\Documentation"; Flags: ignoreversion
Source: "{#Payload}\build.json"; DestDir: "{app}"; Flags: ignoreversion
[Icons]
Name: "{group}\ORION Studio"; Filename: "{app}\Integrated\ORION.exe"; WorkingDir: "{app}\Integrated"
Name: "{group}\ORION Studio (native fallback)"; Filename: "{app}\Standalone\ORION.exe"; WorkingDir: "{app}\Standalone"
Name: "{group}\Operating Manual"; Filename: "{app}\Documentation\OPERATING-MANUAL.md"
Name: "{group}\Uninstall ORION Studio"; Filename: "{uninstallexe}"
Name: "{autodesktop}\ORION Studio"; Filename: "{app}\Integrated\ORION.exe"; Tasks: desktopicon
[Run]
Filename: "{app}\Integrated\ORION.exe"; Description: "Launch ORION Studio"; Flags: nowait postinstall skipifsilent
