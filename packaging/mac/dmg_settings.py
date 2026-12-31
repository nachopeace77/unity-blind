# Ajustes de dmgbuild para el instalador .dmg de Unity Blind Pro (negro, español e inglés).
# Lo usa packaging/mac/compilar-unity-blind-mac.sh. dmgbuild escribe la ventana del instalador
# directamente (fondo, tamaño, iconos y posiciones) sin usar Finder ni pedir permisos de automatización.
# Variables que llegan por -D desde el script: app, fondo
import os.path

application = defines["app"]          # ruta al "Unity Blind Pro.app" ya firmado
appname = os.path.basename(application)

format = "UDZO"
compression_level = 9
filesystem = "HFS+"
size = None                            # dmgbuild calcula el tamaño

files = [application]
symlinks = {"Applications": "/Applications"}
hide_extensions = [appname]

# Ventana del instalador: el fondo mide 660 × 400; la ventana suma la barra de título (~32) para que no se corte abajo
background = defines["fondo"]          # .tiff con @1x y @2x (nítido en Retina)
window_rect = ((200, 120), (660, 432))
show_status_bar = False
show_tab_view = False
show_toolbar = False
show_pathbar = False
show_sidebar = False
sidebar_width = 0
default_view = "icon-view"

icon_size = 128
text_size = 13
arrange_by = None
icon_locations = {
    appname: (170, 196),
    "Applications": (490, 196),
}
