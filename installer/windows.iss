; Instalador de Windows de Donatello Audio Rack (VST3 de 64 bits)
#ifndef AppVer
  #define AppVer "0.1.0"
#endif

[Setup]
AppId={{6E7B3C1A-4D2F-4F7E-9C3A-DA70A11A0B5C}
AppName=Donatello Audio Rack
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
OutputBaseFilename=Donatello Audio Rack Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallFilesDir={commonappdata}\Donatello Audio Rack
UninstallDisplayName=Donatello Audio Rack

[Languages]
Name: "es"; MessagesFile: "compiler:Languages\Spanish.isl"
Name: "en"; MessagesFile: "compiler:Default.isl"

[InstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\Donatello Audio Rack.vst3"

[Files]
Source: "..\out\Donatello Audio Rack.vst3\*"; DestDir: "{commoncf64}\VST3\Donatello Audio Rack.vst3"; Flags: recursesubdirs createallsubdirs ignoreversion
