; Instalador de Windows de AC Delay (VST3 de 64 bits)
#ifndef AppVer
  #define AppVer "0.1.0"
#endif

[Setup]
AppId={{B41E7D92-0C58-4A3B-9E21-7F6A2D45C8E3}
AppName=AC Delay
AppVersion={#AppVer}
AppPublisher=Angel Cano
AppPublisherURL=https://www.angelcano.com
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableReadyPage=no
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
OutputDir=Output
OutputBaseFilename=AC Delay Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallFilesDir={commonappdata}\AC Delay
UninstallDisplayName=AC Delay

[Languages]
Name: "es"; MessagesFile: "compiler:Languages\Spanish.isl"
Name: "en"; MessagesFile: "compiler:Default.isl"

[InstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\AC Delay.vst3"

[Files]
Source: "..\out\AC Delay.vst3\*"; DestDir: "{commoncf64}\VST3\AC Delay.vst3"; Flags: recursesubdirs createallsubdirs ignoreversion
