# Showcase Tools (Geode, Android)

Mod para Geometry Dash 2.2081 + Geode. Funciones:

- **Botón flotante** con cara de dificultad Normal (arrastrable; toca para abrir el menú).
- **Macro**: graba en modo práctica (con checkpoints) y la reproduce en modo normal.
- **Speedhack**: grabas en cámara lenta; al reproducir la macro siempre va a 1.0x.
- **Noclip con accuracy** (porcentaje en pantalla, mínimo opcional para que mueras si baja de X%).
- **Contador de frames** y **Frame Stepper** (botón "Step").
- **Indicador de cheats** (verde = limpio, rojo = lista de cheats activos).
- **Safe Mode** (siempre activo): si hubo cheats en el intento, no se guarda completación ni porcentaje.

Las macros se guardan por nivel en la carpeta de datos del mod (`macros/<id>.txt`).

## Cómo compilarlo desde el celular (GitHub)

1. Crea un repo en GitHub y sube todo el contenido de esta carpeta.
2. Pestaña **Actions** → **Build Showcase Tools (Android)** → **Run workflow**.
3. Cuando termine, descarga el artifact `showcase-tools-geode` (trae el `.geode` con android32 y android64).
4. Copia el `.geode` a `Android/media/com.geode.launcher/game/geode/mods/` y reinicia el juego.

Antes de compilar, cambia `"developer": "TuNombre"` en `mod.json` (y el `id` si quieres).

## Aviso

Este código no se pudo compilar en el entorno donde se escribió (sin Geode SDK ni NDK).
Si el primer build marca errores, lo más probable son nombres de miembros de los bindings
(`m_gameState.m_currentProgress`, `m_isTestMode`, `m_anticheatSpike`) o la firma de algún hook
en tu versión del SDK; son correcciones de una línea.
Si la cara del botón no se ve como "Normal", cambia el número en `diffIcon_02_btn_001.png` (src/ui.cpp).
