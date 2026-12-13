#ifndef Payload
  #error Payload required
#endif
#ifndef Output
  #error Output required
#endif
[Setup]
AppId={{EAD1201A-08D8-4865-9B40-8154A0E54F1D}
AppName=ORION Studio RC7 Test
AppVersion=1.0.0-rc.7
DefaultDirName={localappdata}\Programs\ORION Studio RC7 Test
DefaultGroupName=ORION Studio RC7 Test
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir={#Output}
OutputBaseFilename=ORION-Studio-RC7-Test-Windows-x64-Setup
DisableProgramGroupPage=yes
UsePreviousAppDir=no
DisableDirPage=yes
CloseApplications=no
RestartApplications=no
Compression=lzma2
SolidCompression=yes
[Files]
Source: "{#Payload}\ORION-Test.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#Payload}\*.md"; DestDir: "{app}\Documentation"; Flags: ignoreversion
Source: "{#Payload}\build.json"; DestDir: "{app}"; Flags: ignoreversion
[Icons]
Name: "{group}\ORION Studio RC7 Test"; Filename: "{app}\ORION-Test.exe"; WorkingDir: "{app}"
[Run]
Filename: "{app}\ORION-Test.exe"; Description: "Launch private RC7 test build"; Flags: nowait postinstall skipifsilent
