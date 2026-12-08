; ============================================================================
;  Instalator Granular Rift (Inno Setup 6.3+)
;  Kompilacja: otwórz w Inno Setup Compiler i naciśnij F9
;  (albo:  iscc installer.iss)
;
;  Zmiana nazwy: zmień MyAppName ORAZ PRODUCT_NAME w CMakeLists.txt
;  (nazwa folderu .vst3 w buildzie = PRODUCT_NAME).
; ============================================================================

#define MyAppName      "Granular Rift"
#define MyAppVersion   "0.1.0"
#define MyPublisher    "YourCompany"
; Ścieżka do artefaktów CMake (względem folderu installer\)
#define BuildDir       "..\build\GranularRift_artefacts\Release"

[Setup]
; Wygeneruj własny GUID (Tools -> Generate GUID) i NIGDY go potem nie zmieniaj
AppId={{B7E2C1A4-5D3F-4E8A-9C61-2F0A7D4B9E13}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher={#MyPublisher}
DefaultDirName={autopf}\{#MyPublisher}\{#MyAppName}
DefaultGroupName={#MyAppName}
DisableProgramGroupPage=yes
OutputDir=output
OutputBaseFilename={#MyAppName}-Setup-{#MyAppVersion}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
; VST3 trafia do C:\Program Files\Common Files\VST3 => potrzebne uprawnienia admina
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
UninstallDisplayName={#MyAppName}

[Types]
Name: "full";   Description: "Pełna instalacja (VST3 + aplikacja Standalone)"
Name: "vst3";   Description: "Tylko VST3 (dla FL Studio)"
Name: "custom"; Description: "Instalacja niestandardowa"; Flags: iscustom

[Components]
Name: "vst3";       Description: "Wtyczka VST3 (FL Studio, Ableton, Reaper...)"; Types: full vst3 custom; Flags: fixed
Name: "standalone"; Description: "Aplikacja Standalone (testy bez DAW)";         Types: full

[Files]
; --- VST3: cały bundle (folder .vst3 z Contents\x86_64-win\...) ---
Source: "{#BuildDir}\VST3\{#MyAppName}.vst3\*"; \
    DestDir: "{commoncf64}\VST3\{#MyAppName}.vst3"; \
    Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs

; --- Standalone (opcjonalnie) ---
Source: "{#BuildDir}\Standalone\{#MyAppName}.exe"; \
    DestDir: "{app}"; Components: standalone; Flags: ignoreversion

[Icons]
Name: "{group}\{#MyAppName} (Standalone)"; Filename: "{app}\{#MyAppName}.exe"; Components: standalone
Name: "{group}\Odinstaluj {#MyAppName}";   Filename: "{uninstallexe}"

[Messages]
FinishedLabel=Instalacja zakończona.%n%nW FL Studio otwórz: Options > Manage plugins > "Find installed plugins" (Start scan), a następnie wyszukaj "{#MyAppName}" w Plugin Database > Installed > Effects.
