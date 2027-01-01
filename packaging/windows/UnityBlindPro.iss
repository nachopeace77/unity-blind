; Unity Blind Pro - Peace Audio Labs
; Instalador de Windows (Inno Setup), mismo estilo que Unity Flow y Unity Vocal Pro: asistente negro grafito.
; Lo genera CMake en Windows:
;   ISCC /DAppVersion=1.0.5 /DSrcDir=<...\UnityBlindPro_artefacts\Release> /O<salida> UnityBlindPro.iss
; Solo programa: instala "Unity Blind Pro.exe" en C:\Program Files\Peace Audio Labs\Unity Blind Pro,
; con acceso directo (con el icono de Unity Blind Pro) en el menu Inicio y en el escritorio.

#ifndef AppVersion
  #define AppVersion "1.0.5"
#endif
#ifndef SrcDir
  #define SrcDir "..\..\build\UnityBlindPro_artefacts\Release"
#endif
#define Art AddBackslash(SourcePath) + "..\artwork\"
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
UninstallDisplayName=Unity Blind Pro {#AppVersion}
UninstallDisplayIcon={app}\unins000.exe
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
; 1.0.3: el idioma se elige solo segun el de Windows (sin preguntar). Si Windows no esta en espanol
; ni en ingles, se usa ingles (el primero de la lista), igual que el programa.
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "spanish"; MessagesFile: "compiler:Languages\Spanish.isl"

[Messages]
spanish.WelcomeLabel2=Este asistente instalará Unity Blind Pro {#AppVersion} de Peace Audio Labs.%n%nComparación a ciegas con el volumen igualado por ganancia fija: sin compresor, sin limitador y sin techo. RMS (regla Samply o AES17) y LUFS, fragmentos, notas y prueba ABX. En español e inglés.%n%nEl programa se instalará en:%nC:\Program Files\Peace Audio Labs\Unity Blind Pro%n%nSi ya tenías una versión anterior, se reemplazará automáticamente.%n%nCierra Unity Blind Pro antes de continuar.
english.WelcomeLabel2=This wizard will install Unity Blind Pro {#AppVersion} by Peace Audio Labs.%n%nBlind, level-matched comparisons using fixed gain only: no compressor, no limiter, no ceiling. RMS (Samply or AES17) and LUFS, sections, ratings and ABX test. In English and Spanish.%n%nThe app will be installed in:%nC:\Program Files\Peace Audio Labs\Unity Blind Pro%n%nAny previous version will be replaced automatically.%n%nPlease close Unity Blind Pro before continuing.
spanish.FinishedLabel=Unity Blind Pro está instalado.%n%nÁbrelo desde el menú Inicio o desde el acceso directo del escritorio. La primera vez, elige tu interfaz de audio en Ajustes.
english.FinishedLabel=Unity Blind Pro is installed.%n%nOpen it from the Start menu or the desktop shortcut. The first time, choose your audio interface in Settings.

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"

[InstallDelete]
; la 1.0.0 instalaba tambien un VST3: ahora es solo programa, asi que se retira
Type: filesandordirs; Name: "{commoncf64}\VST3\Unity Blind Pro.vst3"

[Files]
Source: "{#SrcDir}\Standalone\{#AppExe}"; DestDir: "{app}"; Flags: ignoreversion
#if FileExists(Art + "UnityBlindPro.ico")
Source: "{#Art}UnityBlindPro.ico"; DestDir: "{app}"; Flags: ignoreversion
#endif

[Icons]
; el acceso directo usa el mismo icono del instalador (antes salia en blanco)
#if FileExists(Art + "UnityBlindPro.ico")
Name: "{group}\Unity Blind Pro"; Filename: "{app}\{#AppExe}"; IconFilename: "{app}\UnityBlindPro.ico"
Name: "{commondesktop}\Unity Blind Pro"; Filename: "{app}\{#AppExe}"; IconFilename: "{app}\UnityBlindPro.ico"; Tasks: desktopicon
#else
Name: "{group}\Unity Blind Pro"; Filename: "{app}\{#AppExe}"
Name: "{commondesktop}\Unity Blind Pro"; Filename: "{app}\{#AppExe}"; Tasks: desktopicon
#endif

[Run]
Filename: "{app}\{#AppExe}"; Description: "{cm:LaunchProgram,Unity Blind Pro}"; Flags: nowait postinstall skipifsilent

[UninstallDelete]
Type: files; Name: "{app}\UnityBlindPro.ico"
