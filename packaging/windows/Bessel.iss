; L'installer di BESSEL per Windows (niente firma digitale): il plugin VST3, nella cartella dei VST3 di Windows dove
; Sol DAW e le altre DAW lo trovano da sole. Lo crea GitHub (.github/workflows/windows.yml) dopo la compilazione.
#define AppName "BESSEL"
#ifndef AppVersion
  #define AppVersion "0.1.0"
#endif
#define Root "..\.."
#define Built Root + "\build-windows\Bessel_artefacts\Release"

[Setup]
AppId={{EF79155F-4A38-4E39-B8C4-ECE5B682C405}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher=Neon
AppPublisherURL=https://github.com/neonmusic/bessel
; Qui solo il programma per disinstallarlo: il plugin va nella cartella dei VST3
DefaultDirName={autopf}\Neon\BESSEL
DisableDirPage=yes
DisableProgramGroupPage=yes
OutputDir={#Root}\installer
OutputBaseFilename=BESSEL Setup
UninstallDisplayName=BESSEL (VST3 plugin)
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
LicenseFile={#Root}\LICENSE

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "italian"; MessagesFile: "compiler:Languages\Italian.isl"

[Files]
Source: "{#Built}\VST3\BESSEL.vst3\*"; DestDir: "{commoncf64}\VST3\BESSEL.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[Messages]
english.FinishedLabel=BESSEL is installed as a VST3 plugin. Rescan your plugins in Sol DAW (or your DAW) and add it to a MIDI track.
italian.FinishedLabel=BESSEL è installato come plugin VST3. Fai ripetere la ricerca dei plugin in Sol DAW (o nella tua DAW) e mettilo su una traccia MIDI.
