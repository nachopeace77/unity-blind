; Unity Blind Pro - Peace Audio Labs
; Instalador de Windows (Inno Setup), mismo estilo que Unity Flow y Unity Vocal Pro: asistente negro grafito.
; Lo genera CMake en Windows:
;   ISCC /DAppVersion=1.0.0 /DSrcDir=<...\UnityBlindPro_artefacts\Release> /O<salida> UnityBlindPro.iss
; Instala el plugin "Unity Blind Pro.vst3" en C:\Program Files\Common Files\VST3 y el programa
; independiente "Unity Blind Pro.exe" en C:\Program Files\Peace Audio Labs\Unity Blind Pro (con acceso directo).

#ifndef AppVersion
  #define AppVersion "1.0.0"
#endif
#ifndef SrcDir
  #define SrcDir "..\..\build\UnityBlindPro_artefacts\Release"
#endif
#define Art AddBackslash(SourcePath) + "..\artwork\"
#define Bundle "Unity Blind Pro.vst3"
#define AppExe "Unity Blind Pro.exe"

[Setup]
AppId={{210E7679-E5CE-49C4-9A9D-3E25C0C6507E}
AppName=Unity Blind Pro
AppVersion={#AppVersion}
AppVerName=Unity Blind Pro {#AppVersion}
AppPublisher=Peace Audio Labs
AppPublisherURL=https://www.peaceaudiolabspro.com
AppCopyright=Copyright (c) Peace Audio Labs
VersionInfoVersion={#AppVersion}
VersionInfoCompany=Peace Audio Labs
VersionInfoDescription=Unity Blind Pro installer
DefaultDirName={commonpf64}\Peace Audio Labs\Unity Blind Pro
DefaultGroupName=Peace Audio Labs
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableReadyPage=no
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
MinVersion=10.0
WizardStyle=modern dark
WizardBackColor=#0b0e13
Compression=lzma2
SolidCompression=yes
OutputBaseFilename=UnityBlindPro-{#AppVersion}-Windows-Installer
UninstallDisplayName=Unity Blind Pro {#AppVersion} (VST3 + programa)
UninstallDisplayIcon={app}\{#AppExe}
ShowLanguageDialog=no
LanguageDetectionMethod=uilanguage
CloseApplications=yes
RestartApplications=no
#if FileExists(Art + "win_wizard_164.bmp")
WizardImageFile={#Art}win_wizard_164.bmp,{#Art}win_wizard_205.bmp,{#Art}win_wizard_246.bmp,{#Art}win_wizard_287.bmp,{#Art}win_wizard_328.bmp
WizardImageStretch=yes
WizardImageBackColor=#0b0e13
#endif
#if FileExists(Art + "win_small_55.bmp")
WizardSmallImageFile={#Art}win_small_55.bmp,{#Art}win_small_69.bmp,{#Art}win_small_83.bmp,{#Art}win_small_96.bmp,{#Art}win_small_110.bmp
#endif
#if FileExists(Art + "UnityBlindPro.ico")
SetupIconFile={#Art}UnityBlindPro.ico
#endif

[Languages]
Name: "spanish"; MessagesFile: "compiler:Languages\Spanish.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Messages]
spanish.WelcomeLabel2=Este asistente instalará Unity Blind Pro {#AppVersion} de Peace Audio Labs.%n%nComparación a ciegas con el volumen igualado por ganancia fija: sin compresor, sin limitador y sin techo. RMS (regla Samply o AES17) y LUFS, fragmentos, notas y prueba ABX.%n%nSe instalan:%n- El plugin VST3 en C:\Program Files\Common Files\VST3%n- El programa independiente en el menú Inicio%n%nSi ya tenías una versión anterior, se reemplazará automáticamente.%n%nCierra tu DAW antes de continuar.
english.WelcomeLabel2=This wizard will install Unity Blind Pro {#AppVersion} by Peace Audio Labs.%n%nBlind, level-matched comparisons using fixed gain only: no compressor, no limiter, no ceiling. RMS (Samply or AES17) and LUFS, fragments, ratings and ABX test.%n%nInstalled:%n- The VST3 plug-in in C:\Program Files\Common Files\VST3%n- The standalone app in the Start menu%n%nAny previous version will be replaced automatically.%n%nPlease close your DAW before continuing.
spanish.FinishedLabel=Unity Blind Pro está instalado.%n%nComo plugin: abre tu DAW, vuelve a escanear los plugins si hace falta y búscalo en Peace Audio Labs > Unity Blind Pro.%nComo programa: ábrelo desde el menú Inicio.
english.FinishedLabel=Unity Blind Pro is installed.%n%nAs a plug-in: open your DAW, rescan plug-ins if needed and look for Peace Audio Labs > Unity Blind Pro.%nAs an app: open it from the Start menu.

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"

[InstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\{#Bundle}"

[Files]
Source: "{#SrcDir}\VST3\{#Bundle}\*"; DestDir: "{commoncf64}\VST3\{#Bundle}"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#SrcDir}\Standalone\{#AppExe}"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\Unity Blind Pro"; Filename: "{app}\{#AppExe}"
Name: "{commondesktop}\Unity Blind Pro"; Filename: "{app}\{#AppExe}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#AppExe}"; Description: "{cm:LaunchProgram,Unity Blind Pro}"; Flags: nowait postinstall skipifsilent

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\{#Bundle}"
