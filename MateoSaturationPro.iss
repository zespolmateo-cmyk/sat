; Instalator Mateo Saturation Pro (Inno Setup 6)
; Instaluje wtyczkę VST3 do C:\Program Files\Common Files\VST3

#define AppName "Mateo Saturation Pro"
#define AppVersion "1.0.0"

[Setup]
AppId={{49324279-AC48-4AF0-B4FE-D37CA67298E3}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher=Mateo
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableReadyPage=no
OutputDir=..\dist
OutputBaseFilename=Mateo-Saturation-Pro-Setup
ArchitecturesAllowed=x64
ArchitecturesInstallIn64BitMode=x64
PrivilegesRequired=admin
Compression=lzma2
SolidCompression=yes
UninstallDisplayName={#AppName}
WizardStyle=modern

[Languages]
Name: "polish"; MessagesFile: "compiler:Languages\Polish.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Files]
Source: "..\build\MateoSaturationPro_artefacts\Release\VST3\Mateo Saturation Pro.vst3\*"; \
    DestDir: "{commoncf64}\VST3\Mateo Saturation Pro.vst3"; Flags: recursesubdirs createallsubdirs ignoreversion

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\Mateo Saturation Pro.vst3"
