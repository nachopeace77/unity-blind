cmake_minimum_required(VERSION 3.22)

project(UNITY_BLIND_PRO VERSION 1.0.5)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
endif()

include(FetchContent)

# JUCE 9 (la misma version que Unity Vocal Pro).
# Para compilar sin descargar: -DFETCHCONTENT_SOURCE_DIR_JUCE=/ruta/JUCE
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        9.0.7
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)

# Icono del programa (el mismo del instalador). Lo genera packaging/artwork/make_art.py antes de compilar.
set(UB_ICON "${CMAKE_CURRENT_SOURCE_DIR}/packaging/artwork/UnityBlindPro-Icono.png")
if(EXISTS "${UB_ICON}")
    set(UB_ICON_ARGS ICON_BIG "${UB_ICON}" ICON_SMALL "${UB_ICON}")
else()
    message(STATUS "Sin icono (packaging/artwork/UnityBlindPro-Icono.png): el programa usara el icono por defecto")
    set(UB_ICON_ARGS "")
endif()

# Solo programa independiente (sin plugin), por decision de Nacho Peace. El motor queda listo por si
# algun dia se quiere volver a sacar el plugin: basta con anadir VST3 / AU en FORMATS.
juce_add_plugin(UnityBlindPro
    COMPANY_NAME                "Peace Audio Labs"
    COMPANY_WEBSITE             "https://www.peaceaudiolabspro.com"
    BUNDLE_ID                   com.peaceaudiolabs.unityblindpro
    PLUGIN_MANUFACTURER_CODE    PeaL
    PLUGIN_CODE                 Ubl1
    FORMATS                     Standalone
    ${UB_ICON_ARGS}
    PRODUCT_NAME                "Unity Blind Pro"
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    VST3_CATEGORIES             Fx Analyzer
    AU_MAIN_TYPE                kAudioUnitType_Effect
    # macOS: el programa no graba (solo reproduce); el texto solo aparece si macOS llegara a pedir el permiso
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT  "Unity Blind Pro no graba audio: solo reproduce tus archivos. / Unity Blind Pro does not record audio: it only plays your files."
    # Mac: el programa declara espanol e ingles, asi los menus y ventanas de macOS (Abrir, Guardar, Salir...) salen en el idioma del sistema
    PLIST_TO_MERGE              "<plist><dict><key>CFBundleDevelopmentRegion</key><string>en</string><key>CFBundleLocalizations</key><array><string>es</string><string>en</string></array><key>CFBundleAllowMixedLocalizations</key><true/></dict></plist>")

juce_add_binary_data(UnityBlindData
    SOURCES
        Resources/unity-onda.png
        Resources/fonts/Barlow-Regular.ttf
        Resources/fonts/Barlow-SemiBold.ttf
        Resources/fonts/Barlow-Bold.ttf
        Resources/fonts/JetBrainsMono.ttf
        Resources/fonts/Allura-Regular.ttf
        Resources/fonts/Inter-Medium.ttf
        Resources/fonts/Inter-SemiBold.ttf)

target_sources(UnityBlindPro
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/engine/Session.cpp
        Source/gui/MainView.cpp)

target_include_directories(UnityBlindPro PRIVATE Source)

target_compile_definitions(UnityBlindPro
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_USE_MP3AUDIOFORMAT=1
        JUCE_USE_FLAC=1
        JUCE_USE_OGGVORBIS=1
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        # ASIO (SDK incluido en JUCE): necesario para tu Apollo y otras interfaces profesionales en Windows
        JUCE_ASIO=1)

target_link_libraries(UnityBlindPro
    PRIVATE
        UnityBlindData
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Programa independiente con ventana propia (minimizar, maximizar / pantalla completa, cerrar)
target_sources(UnityBlindPro_Standalone PRIVATE Source/StandaloneApp.cpp)
target_compile_definitions(UnityBlindPro_Standalone PRIVATE JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1)

# ---------------------------------------------------------------- Instalador de Windows
# build/installer/UnityBlindPro-<version>-Windows-Installer.exe (programa + desinstalador, Inno Setup)
option(UB_BUILD_INSTALLER "Crear el instalador de Windows" ON)
set(UB_INSTALLER_DIR "${CMAKE_CURRENT_BINARY_DIR}/installer")
if(UB_BUILD_INSTALLER AND WIN32 AND TARGET UnityBlindPro_Standalone)
    if(NOT UB_ISCC)
        set(_inno_pkg "${CMAKE_CURRENT_BINARY_DIR}/innosetup.nupkg")
        set(_inno_dir "${CMAKE_CURRENT_BINARY_DIR}/innosetup")
        if(NOT EXISTS "${_inno_dir}")
            message(STATUS "Descargando el compilador de Inno Setup")
            file(DOWNLOAD "https://www.nuget.org/api/v2/package/Tools.InnoSetup/7.1.0" "${_inno_pkg}"
                 TLS_VERIFY ON STATUS _inno_status)
            list(GET _inno_status 0 _inno_code)
            if(_inno_code EQUAL 0)
                file(ARCHIVE_EXTRACT INPUT "${_inno_pkg}" DESTINATION "${_inno_dir}")
            endif()
        endif()
        file(GLOB_RECURSE _iscc_found "${_inno_dir}/ISCC.exe")
        if(_iscc_found)
            list(GET _iscc_found 0 _iscc_first)
            set(UB_ISCC "${_iscc_first}" CACHE FILEPATH "Compilador de Inno Setup" FORCE)
        endif()
    endif()
    if(UB_ISCC)
        add_custom_target(UnityBlindInstaller ALL
            COMMAND "${UB_ISCC}" /Q
                    "/DAppVersion=${PROJECT_VERSION}"
                    "/DSrcDir=${CMAKE_CURRENT_BINARY_DIR}/UnityBlindPro_artefacts/$<CONFIG>"
                    "/O${UB_INSTALLER_DIR}"
                    "${CMAKE_CURRENT_SOURCE_DIR}/packaging/windows/UnityBlindPro.iss"
            COMMENT "Creando el instalador de Windows"
            VERBATIM)
        add_dependencies(UnityBlindInstaller UnityBlindPro_Standalone)
    else()
        message(WARNING "No se encontro Inno Setup: no se creara el instalador de Windows")
    endif()
endif()

# Pruebas del motor (medicion Samply/AES17/LUFS, igualacion transparente, ABX). -DUB_BUILD_TESTS=ON
option(UB_BUILD_TESTS "Compilar pruebas del motor" OFF)
if(UB_BUILD_TESTS)
    juce_add_console_app(UbTests PRODUCT_NAME "UbTests")
    target_sources(UbTests PRIVATE Tests/EngineTests.cpp Source/engine/Session.cpp)
    target_include_directories(UbTests PRIVATE Source)
    target_compile_definitions(UbTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_USE_MP3AUDIOFORMAT=1 JUCE_USE_FLAC=1)
    target_link_libraries(UbTests PRIVATE juce::juce_audio_formats juce::juce_audio_basics juce::juce_events juce::juce_data_structures
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()

# Capturas de la interfaz con audio de prueba (-DUB_SNAPSHOT_TOOL=ON, para revisar el diseno)
option(UB_SNAPSHOT_TOOL "Herramienta de capturas de la interfaz" OFF)
if(UB_SNAPSHOT_TOOL)
    juce_add_console_app(UbSnapshot PRODUCT_NAME "UbSnapshot")
    target_sources(UbSnapshot PRIVATE Tests/Snapshot.cpp)
    target_include_directories(UbSnapshot PRIVATE Source "${juce_SOURCE_DIR}/modules" "${CMAKE_BINARY_DIR}/UnityBlindPro_artefacts/JuceLibraryCode" "${CMAKE_BINARY_DIR}/juce_binarydata_UnityBlindData/JuceLibraryCode")
    target_link_libraries(UbSnapshot PRIVATE UnityBlindPro)
    target_compile_definitions(UbSnapshot PRIVATE $<TARGET_PROPERTY:UnityBlindPro,COMPILE_DEFINITIONS>)
endif()
