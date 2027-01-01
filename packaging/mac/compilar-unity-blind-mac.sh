#!/bin/bash
# ============================================================================
#  Unity Blind Pro · Compilación para macOS (Mac mini Apple Silicon)
#  Peace Audio Labs · Designed by Nacho Peace
#
#  Uso (desde la Terminal):
#     cd ~/Downloads
#     bash compilar-unity-blind-mac.sh
#
#  Qué hace:
#   1. Comprueba Command Line Tools, CMake, git y gh (GitHub CLI con sesión iniciada).
#   2. Descarga una copia limpia del código de unity-blind en Descargas.
#   3. Compila y ejecuta las pruebas del motor (las mismas 14 de Windows).
#   4. Compila el programa universal (Apple Silicon + Intel) con CMake "Unix Makefiles".
#   5. Lo firma ad-hoc (necesario en Apple Silicon sin cuenta de Apple Developer).
#   6. Crea el instalador .dmg negro (arrastrar a Aplicaciones, texto en español e inglés).
#   7. Te pregunta "SI" antes de subir nada a GitHub.
#   8. Sube el .dmg a la Release de la versión (gh release upload) para que salga en Peace Audio Hub.
#
#  No usa sudo, no cambia código, no hace commit ni push.
#  Todo queda registrado en Descargas (UnityBlindPro-mac-AAAAMMDD-HHMMSS.log).
#  Si algo falla, se detiene y te dice en qué paso.
# ============================================================================

# Mantener la Mac despierta mientras compila
if [ -z "$UBP_CAFFEINATED" ]; then
  export UBP_CAFFEINATED=1
  exec caffeinate -dimsu /bin/bash "$0" "$@"
fi

set -euo pipefail

REPO="nachopeace77/unity-blind"
BASE="$HOME/Downloads"
WORK="$BASE/unity-blind-build"
LOG="$BASE/UnityBlindPro-mac-$(date +%Y%m%d-%H%M%S).log"
DMG_NAME="UnityBlindPro-macOS-Installer.dmg"   # nombre que busca Peace Audio Hub

exec > >(tee -a "$LOG") 2>&1

MINT=$'\033[38;5;79m'; RED=$'\033[31m'; GREEN=$'\033[32m'; DIM=$'\033[2m'; RESET=$'\033[0m'
PASO="inicio"
paso() { PASO="$1"; echo; echo "${MINT}━━━ $1 ━━━${RESET}"; }
fallo() {
  echo
  echo "${RED}✖ La compilación se detuvo en el paso: ${PASO}${RESET}"
  echo "  Registro completo: $LOG"
  echo "  Mándame el registro y lo revisamos."
  # si quedó un .dmg montado, se desmonta
  [ -n "${MNT:-}" ] && hdiutil detach "$MNT" -quiet -force >/dev/null 2>&1 || true
}
trap fallo ERR

echo "${MINT}UNITY BLIND PRO · COMPILACIÓN PARA MACOS${RESET}"
echo "${DIM}Registro: $LOG${RESET}"

# ---------------------------------------------------------------- 1
paso "1/8 · Comprobando herramientas"
xcode-select -p >/dev/null 2>&1 || { echo "${RED}Faltan las Command Line Tools.${RESET} Ejecuta: xcode-select --install"; exit 1; }
command -v cmake >/dev/null 2>&1 || { echo "${RED}Falta CMake.${RESET} Instálalo desde https://cmake.org/download (instalador .dmg) y vuelve a ejecutar."; exit 1; }
command -v git   >/dev/null 2>&1 || { echo "${RED}Falta git.${RESET} Ejecuta: xcode-select --install"; exit 1; }
command -v gh    >/dev/null 2>&1 || { echo "${RED}Falta GitHub CLI (gh).${RESET} Instálalo desde https://cli.github.com"; exit 1; }
if ! gh auth status >/dev/null 2>&1; then
  echo "${RED}gh no tiene sesión iniciada.${RESET} Ejecuta tú mismo: gh auth login"
  exit 1
fi
echo "$(cmake --version | head -1) · $(git --version) · $(gh --version | head -1)"
echo "Compilador: $(clang --version | head -1)"
echo "Mac: $(sw_vers -productName) $(sw_vers -productVersion) · $(uname -m) · $(sysctl -n hw.ncpu) núcleos"

# ---------------------------------------------------------------- 2
paso "2/8 · Descargando el código (copia limpia)"
rm -rf "$WORK"
git clone --depth 1 "https://github.com/$REPO.git" "$WORK"
cd "$WORK"
VERSION=$(sed -n 's/^project(UNITY_BLIND_PRO VERSION \([0-9.]*\)).*/\1/p' CMakeLists.txt)
[ -n "$VERSION" ] || { echo "${RED}No se pudo leer la versión en CMakeLists.txt${RESET}"; false; }
TAG="v$VERSION"
echo "Versión a compilar: ${MINT}$VERSION${RESET} (commit $(git rev-parse --short HEAD))"
# icono del programa (en Windows lo genera la compilación en la nube; en Mac viene ya hecho)
cp packaging/mac/UnityBlindPro-Icono.png packaging/artwork/UnityBlindPro-Icono.png

# ---------------------------------------------------------------- 3
paso "3/8 · Configurando (CMake · Unix Makefiles · universal)"
JOBS=$(sysctl -n hw.ncpu)
cmake -S . -B build -G "Unix Makefiles" \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" \
  -DUB_BUILD_TESTS=ON \
  -DUB_BUILD_INSTALLER=OFF

# ---------------------------------------------------------------- 4
paso "4/8 · Pruebas del motor (las mismas de Windows)"
cmake --build build --target UbTests -j"$JOBS"
TESTS=$(find build -type f -name UbTests -perm -u+x | head -1)
[ -x "$TESTS" ] || { echo "${RED}No se encontró UbTests${RESET}"; false; }
"$TESTS"

# ---------------------------------------------------------------- 5
paso "5/8 · Compilando Unity Blind Pro (Apple Silicon + Intel)"
cmake --build build --target UnityBlindPro_Standalone -j"$JOBS"
APP="build/UnityBlindPro_artefacts/Release/Standalone/Unity Blind Pro.app"
[ -d "$APP" ] || APP=$(find build -type d -name "Unity Blind Pro.app" | head -1)
[ -d "$APP" ] || { echo "${RED}No se encontró la app compilada.${RESET}"; false; }
echo "App: $APP"
echo "Arquitecturas: $(lipo -archs "$APP/Contents/MacOS/Unity Blind Pro")"
echo "Versión en la app: $(/usr/libexec/PlistBuddy -c 'Print CFBundleShortVersionString' "$APP/Contents/Info.plist")"

# ---------------------------------------------------------------- 6
paso "6/8 · Firmando (ad-hoc)"
xattr -cr "$APP"
# 1.0.5: "hardened runtime" + permiso de microfono en false: macOS ya no pide el microfono al abrir
# (la Apollo es de entrada y salida y, sin esto, macOS pregunta aunque el programa solo reproduce)
codesign --force --deep --options runtime --entitlements packaging/mac/UnityBlindPro.entitlements --sign - "$APP"
codesign -d --entitlements - "$APP" 2>/dev/null | grep -q "audio-input" && echo "${GREEN}✔ Sin permiso de micrófono (hardened runtime)${RESET}"
codesign --verify --deep --strict "$APP" && echo "${GREEN}✔ Firma ad-hoc correcta${RESET}"

# ---------------------------------------------------------------- 7
paso "7/8 · Creando el instalador .dmg (negro, español e inglés)"
DIST="$WORK/dist"; STAGE="$WORK/dmg-stage"; RW="$WORK/rw.dmg"
rm -rf "$DIST" "$STAGE" "$RW"; mkdir -p "$DIST" "$STAGE/.background"
# fondo @1x + @2x en un solo archivo (nítido en pantallas Retina)
tiffutil -cathidpicheck packaging/mac/mac_dmg_fondo.png "packaging/mac/mac_dmg_fondo@2x.png" -out "$STAGE/.background/fondo.tiff"
VOL="Unity Blind Pro $VERSION"

# Método principal: dmgbuild (escribe la ventana negra directamente, sin Finder ni permisos).
# Se instala solo dentro de la carpeta de compilación (entorno de Python aparte, sin sudo, no toca el sistema).
DMG_OK=0
VENV="$WORK/venv-dmg"
if python3 -m venv "$VENV" >/dev/null 2>&1 \
   && "$VENV/bin/python" -m pip install -q --disable-pip-version-check "dmgbuild==1.6.2" "ds_store==1.3.1" "mac_alias==2.2.2"; then
  echo "dmgbuild listo (sin Finder, sin permisos de automatización)."
  # Fondo oscuro declarado (además de la imagen): así Finder escribe los nombres de los iconos en blanco y no en gris oscuro
  CORE=$("$VENV/bin/python" -c "import dmgbuild.core as c; print(c.__file__)")
  sed -i '' -e 's/"backgroundColorRed": 1.0/"backgroundColorRed": 0.04/' -e 's/"backgroundColorGreen": 1.0/"backgroundColorGreen": 0.06/' -e 's/"backgroundColorBlue": 1.0/"backgroundColorBlue": 0.08/' "$CORE" || true
  if "$VENV/bin/dmgbuild" -s packaging/mac/dmg_settings.py \
        -D app="$PWD/$APP" -D fondo="$STAGE/.background/fondo.tiff" \
        "$VOL" "$DIST/$DMG_NAME"; then
    DMG_OK=1
    echo "${GREEN}✔ Ventana negra del instalador creada con dmgbuild${RESET}"
  fi
fi

if [ "$DMG_OK" != "1" ]; then
  echo "${DIM}(dmgbuild no disponible: se usa el método con Finder.)${RESET}"
  rm -f "$DIST/$DMG_NAME"
  ditto "$APP" "$STAGE/Unity Blind Pro.app"
  ln -s /Applications "$STAGE/Applications"
  hdiutil create -quiet -srcfolder "$STAGE" -volname "$VOL" -fs HFS+ -format UDRW -size 200m "$RW"
  MNT="/Volumes/$VOL"
  [ -d "$MNT" ] && hdiutil detach "$MNT" -quiet -force || true
  hdiutil attach "$RW" -readwrite -noverify -noautoopen -mountpoint "$MNT" -quiet
  sleep 2
  echo "Si macOS pregunta «Terminal quiere controlar Finder», haz clic en Permitir (espera hasta 10 minutos)."
  osascript <<OSA || echo "${DIM}(No se pudo ajustar la ventana con Finder; el .dmg funciona igual.)${RESET}"
with timeout of 600 seconds
tell application "Finder"
  tell disk "$VOL"
    open
    set current view of container window to icon view
    set toolbar visible of container window to false
    set statusbar visible of container window to false
    set the bounds of container window to {200, 120, 860, 520}
    set opts to the icon view options of container window
    set arrangement of opts to not arranged
    set icon size of opts to 128
    set text size of opts to 13
    set background picture of opts to file ".background:fondo.tiff"
    set position of item "Unity Blind Pro.app" of container window to {170, 196}
    set position of item "Applications" of container window to {490, 196}
    update without registering applications
    delay 2
    close
  end tell
end tell
end timeout
OSA
  sync
  hdiutil detach "$MNT" -quiet || hdiutil detach "$MNT" -quiet -force
  MNT=""
  hdiutil convert "$RW" -quiet -format UDZO -imagekey zlib-level=9 -o "$DIST/$DMG_NAME"
  rm -f "$RW"
fi
hdiutil verify "$DIST/$DMG_NAME" -quiet && echo "${GREEN}✔ Instalador verificado${RESET}"
ls -lh "$DIST/$DMG_NAME"

# ---------------------------------------------------------------- 8
paso "8/8 · Publicar en GitHub"
if ! gh release view "$TAG" --repo "$REPO" >/dev/null 2>&1; then
  echo "${RED}No existe la Release $TAG en GitHub.${RESET} Primero hay que compilar esa versión para Windows."
  echo "El instalador quedó en: $DIST/$DMG_NAME"
  trap - ERR
  exit 1
fi
echo "Se va a subir a la Release ${MINT}$TAG${RESET} de $REPO:"
echo "   • $DMG_NAME"
echo "(Peace Audio Hub lo mostrará como actualización en Mac.)"
echo
read -r -p "¿Publicar el instalador de Mac en GitHub? Escribe SI para continuar: " RESP
if [ "$RESP" != "SI" ]; then
  echo "No se publicó nada. El instalador quedó en: $DIST/$DMG_NAME"
  trap - ERR
  exit 0
fi
gh release upload "$TAG" --repo "$REPO" --clobber "$DIST/$DMG_NAME"

trap - ERR
echo
echo "${GREEN}✔ Listo. Unity Blind Pro $VERSION para Mac publicado.${RESET}"
echo "  Descarga: https://github.com/$REPO/releases/download/$TAG/$DMG_NAME"
echo "  Registro: $LOG"
