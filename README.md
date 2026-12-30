# Unity Blind Pro — Peace Audio Labs

Comparación a ciegas con el volumen igualado (VST3 / AU + programa independiente). Código fuente.

## Qué hace

- **Archivos:** cargas hasta 16 versiones (masters, o una voz con varios compresores), se ocultan los nombres y se mezcla el orden. Al cambiar de versión sigue en la misma posición, con un crossfade corto para que no se oiga el corte.
- **Igualar:** cada versión baja con **ganancia fija** hasta el nivel de la más baja, que no se toca. Sin compresor, sin limitador y sin techo; nunca se sube el volumen. La dinámica y los armónicos no cambian (prueba nula < −150 dBFS en `Tests/`).
- **Medición:** RMS con la regla **Samply** de UnityLink Studio (por defecto) o **AES17 +3 dB** (Peace Monitor / bx_meter), y LUFS integrado BS.1770-4. Solo cambia el número que se ve; la igualación es la misma.
- **Fragmento:** canción completa, 1:00, 1:30, 2:00 o a medida, en loop.
- **Notas y favorita**, **prueba ABX** con probabilidad estadística, **Resultados** con nombres reales, exportar CSV y WAV igualados.
- **En vivo:** dentro del DAW, todas las instancias se enlazan; suena solo la elegida y todas se igualan con ganancia fija.

## Compilar

La compilación en GitHub es **solo manual** (Actions → Build → Run workflow). Subir código no compila nada.
El instalador de Windows se publica en `nachopeace77/unity-blind-releases` si este repo tiene el secreto `RELEASES_TOKEN`.

Local: `cmake -S . -B build -DUB_BUILD_TESTS=ON && cmake --build build --config Release`
