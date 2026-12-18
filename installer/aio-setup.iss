; AIO Audio - installer for all AIO plugins and apps (Inno Setup 6)
; Build: iscc /DBuildDir=<path to cmake build dir> /DAppVer=1.0.x installer\aio-setup.iss

#ifndef BuildDir
  #define BuildDir "..\build"
#endif
#ifndef AppVer
  #define AppVer "1.0.0"
#endif
#define VocalDir   BuildDir + "\AIOVocal_artefacts\Release"
#define TuneDir    BuildDir + "\AIOTune_artefacts\Release"
#define HarmonyDir BuildDir + "\AIOHarmony_artefacts\Release"
#define ChopDir    BuildDir + "\AIOChop_artefacts\Release"
#define ShapeDir   BuildDir + "\AIOShape_artefacts\Release"
#define RefDir     BuildDir + "\AIOReference_artefacts\Release"

[Setup]
AppId={{6B0E2C1A-4D2F-4F7B-9A2E-3C5D7E9F1A2B}
AppName=AIO Audio
AppVersion={#AppVer}
AppVerName=AIO Audio {#AppVer}
AppPublisher=AIO Audio
AppPublisherURL=https://github.com/dr123359-del/aio-vocal
AppSupportURL=https://github.com/dr123359-del/aio-vocal
DefaultDirName={autopf}\AIO Audio
DefaultGroupName=AIO Audio
DisableProgramGroupPage=yes
OutputDir=.
OutputBaseFilename=AIO-Setup
SetupIconFile=aio.ico
UninstallDisplayIcon={app}\aio.ico
WizardImageFile=wizard.bmp
WizardSmallImageFile=wizard-small.bmp
WizardStyle=modern
Compression=lzma2/max
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
CloseApplications=yes
RestartApplications=no
InfoAfterFile=after-install.txt

[Types]
Name: "full"; Description: "Everything (recommended)"
Name: "custom"; Description: "Choose what to install"; Flags: iscustom

[Components]
Name: "vocal";     Description: "AIO Vocal - auto vocal mix & master (VST3)";        Types: full custom
Name: "tune";      Description: "AIO Tune - pitch correction (VST3)";                Types: full custom
Name: "harmony";   Description: "AIO Harmony - vocal harmonizer (VST3)";             Types: full custom
Name: "chop";      Description: "AIO Chop - vocal glitch (VST3)";                    Types: full custom
Name: "shape";     Description: "AIO Shape - time & volume shaper (VST3)";           Types: full custom
Name: "reference"; Description: "AIO Reference - compare your mix with a reference (app)"; Types: full custom
Name: "standalone"; Description: "Standalone versions of the plugins (run without FL Studio)"; Types: full

[Tasks]
Name: "desktopicon"; Description: "Desktop shortcut for AIO Reference"; Components: reference

[Files]
; pluginy VST3 -> C:\Program Files\Common Files\VST3 (tu FL Studio szuka domyślnie)
Source: "{#VocalDir}\VST3\AIO Vocal.vst3\*";     DestDir: "{commoncf64}\VST3\AIO Vocal.vst3";   Components: vocal;   Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#TuneDir}\VST3\AIO Tune.vst3\*";       DestDir: "{commoncf64}\VST3\AIO Tune.vst3";    Components: tune;    Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#HarmonyDir}\VST3\AIO Harmony.vst3\*"; DestDir: "{commoncf64}\VST3\AIO Harmony.vst3"; Components: harmony; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#ChopDir}\VST3\AIO Chop.vst3\*";       DestDir: "{commoncf64}\VST3\AIO Chop.vst3";    Components: chop;    Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#ShapeDir}\VST3\AIO Shape.vst3\*";     DestDir: "{commoncf64}\VST3\AIO Shape.vst3";   Components: shape;   Flags: ignoreversion recursesubdirs createallsubdirs
; aplikacje
Source: "{#RefDir}\AIO Reference.exe";     DestDir: "{app}"; Components: reference;  Flags: ignoreversion
Source: "{#VocalDir}\Standalone\AIO Vocal.exe";      DestDir: "{app}"; Components: standalone and vocal;   Flags: ignoreversion
Source: "{#TuneDir}\Standalone\AIO Tune.exe";        DestDir: "{app}"; Components: standalone and tune;    Flags: ignoreversion
Source: "{#HarmonyDir}\Standalone\AIO Harmony.exe";  DestDir: "{app}"; Components: standalone and harmony; Flags: ignoreversion
Source: "{#ChopDir}\Standalone\AIO Chop.exe";        DestDir: "{app}"; Components: standalone and chop;    Flags: ignoreversion
Source: "{#ShapeDir}\Standalone\AIO Shape.exe";      DestDir: "{app}"; Components: standalone and shape;   Flags: ignoreversion
Source: "aio.ico";            DestDir: "{app}"; Flags: ignoreversion
Source: "..\README.md";       DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\AIO Reference";     Filename: "{app}\AIO Reference.exe"; Components: reference
Name: "{group}\AIO Vocal (standalone)";   Filename: "{app}\AIO Vocal.exe";   Components: standalone and vocal
Name: "{group}\AIO Tune (standalone)";    Filename: "{app}\AIO Tune.exe";    Components: standalone and tune
Name: "{group}\AIO Harmony (standalone)"; Filename: "{app}\AIO Harmony.exe"; Components: standalone and harmony
Name: "{group}\AIO Chop (standalone)";    Filename: "{app}\AIO Chop.exe";    Components: standalone and chop
Name: "{group}\AIO Shape (standalone)";   Filename: "{app}\AIO Shape.exe";   Components: standalone and shape
Name: "{group}\Read me";           Filename: "{app}\README.md"
Name: "{group}\Uninstall AIO Audio"; Filename: "{uninstallexe}"
Name: "{autodesktop}\AIO Reference"; Filename: "{app}\AIO Reference.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\AIO Reference.exe"; Description: "Open AIO Reference now"; Components: reference; Flags: nowait postinstall skipifsilent unchecked

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\AIO Vocal.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\AIO Tune.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\AIO Harmony.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\AIO Chop.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\AIO Shape.vst3"
