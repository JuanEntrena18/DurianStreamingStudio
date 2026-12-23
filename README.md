<p align="center">
  <img src="docs/images/durian-logo.png" alt="Durian Streaming Studio Logo" width="160" />
</p>

<h1 align="center">Durian Streaming Studio</h1>

<p align="center">
  <strong>Estudio de streaming nativo, local-first y open-source construido sobre OBS Studio (C++ / Qt 6 / libobs)</strong>
</p>

<p align="center">
  <a href="COPYING"><img src="https://img.shields.io/badge/License-GPL--2.0--or--later-22c55e?style=flat-square" alt="License: GPL-2.0-or-later" /></a>
  <img src="https://img.shields.io/badge/Engine-OBS%20Studio%2033%20%2B%20Qt%206-7c3aed?style=flat-square" alt="OBS Studio 33 + Qt 6" />
  <img src="https://img.shields.io/badge/Platform-Windows%20x64-0ea5e9?style=flat-square" alt="Windows x64" />
  <img src="https://img.shields.io/badge/Privacy-100%25%20Local--First-f59e0b?style=flat-square" alt="100% Local-First" />
</p>

---

## ¿Qué es Durian Streaming Studio?

**Durian Streaming Studio** es un fork nativo y de código abierto de [OBS Studio](https://obsproject.com/) que integra directamente en **C++ / Qt 6 / `libobs`** las herramientas modernas que un streamer necesita en directo —sin suscripciones en la nube, sin depender de servicios externos y con el mínimo consumo de CPU/GPU:

- **100% Local-First:** Tus tokens (cifrados con AES-256-GCM en el motor y Stream Keys RTMP cifradas con DPAPI en Windows), escenas, configuraciones, historial y estadísticas viven exclusivamente en tu máquina.
- **11 Docks 100% Nativos en Qt 6 (0 docks CEF al arrancar):** Gestor del Stream, Chat Multistream, Feed de Actividad (TW + YT), Acciones Rápidas, Multistream RTMP con encoder GPU compartido, Estadísticas visuales interactivas, Sorteos, Predicciones, Catálogo de +57 Game Overlays, Vibe Daemons, Configuración y Chat Transparente sobre juegos con click-through Win32 y atajos configurables en OBS.
- **Ecosistema de Overlays integrado:** Más de **57 overlays** listos para usar con inyección en **1 clic** directamente como `Browser Source` en `libobs`.
- **Migración sin fricción desde OBS Studio:** Importador integrado de escenas y perfiles existentes (compatible con modo portable y respaldo seguro) sin sobrescribir tu instalación original de OBS.

---

## Galería del Proyecto

> **Cómo añadir tus capturas:** guarda las imágenes en [`docs/images/`](docs/images/README.md) con los nombres indicados y descomenta el bloque correspondiente abajo.

<!--
### Interfaz principal (Tema Durian Obsidian)
![Durian Streaming Studio - Interfaz principal](docs/images/studio-main.png)

### Chat Transparente nativo Qt 6 sobre juegos (3 estilos + Click-Through Win32)
![Chat Transparente nativo Qt 6](docs/images/transparent-chat.png)

### Paneles nativos Qt 6: Acciones Rápidas, Feed de Actividad y Multistream RTMP
![Paneles nativos Qt 6](docs/images/native-docks.png)

### +57 Overlays con inyección en 1 clic y Estadísticas / KPIs
| Overlays | Estadísticas y KPIs |
| --- | --- |
| ![Overlays](docs/images/overlays-gallery.png) | ![KPIs](docs/images/analytics-kpis.png) |
-->

---

## Arquitectura y Módulos

El núcleo diferencial de Durian Streaming Studio reside en el módulo de primera clase [`plugins/durian-bridge/`](plugins/durian-bridge/), acoplado a `libobs` y al motor local (`durian-engine`):

### Módulos 100% Nativos (C++ / Qt 6 / `libobs` — 0 docks CEF)
| Módulo | Descripción |
| --- | --- |
| **Chat Transparente Nativo + Gestor TTS** | Ventana transparente per-pixel (`WA_TranslucentBackground` + `QPainter`) con barra de control cómoda, 3 estilos, modo Click-Through Win32 (`Ctrl+Shift+T`) y **Gestor de Voces TTS** (catálogo de 10 voces **Piper Neural** en 1 clic, importación de modelos `.onnx` propios y voces **Windows SAPI5**). |
| **Durian: Gestor del Stream + Audio Ducking** | Centro de realización nativo con eventos `libobs`, tally ON AIR, telemetría, control de audio rápido, **Audio Ducking en 1 clic** (sidechain automático con 3 presets: Suave / Estándar / Fuerte), escenas y título + autocompletado de juegos/categorías Twitch y YouTube. |
| **Durian: Chat Multistream** | Chat unificado Twitch + YouTube en Qt 6 (`QListView` Model/View) con filtros, buscador, resaltado de Super Chats/menciones, moderación rápida en menú contextual y barra de envío. |
| **Durian: Comandos** | Gestor nativo de comandos personalizados (`!`) para Twitch y YouTube con variables dinámicas (`{user}`, `{game}`, `{uptime}`, `{viewers}`, `{count}`, `{random}`), alias, cooldowns, filtro Solo Mods e importación/exportación JSON. |
| **Durian: Acciones Rápidas** | Consola táctil estilo Stream Deck (`QPainter` con bancos *Todos / Directo / Chat / Escenas*), iconos vectoriales `Qt6::Svg`, grabación, Replay Buffer y moderación rápida. |
| **Durian: Feed de Actividad (TW + YT)** | Feed unificado en tiempo real (`QAbstractListModel` + proxy) con filtros por plataforma/evento y simulador integrado. |
| **Durian: Multistream RTMP + Vertical 9:16** | Emisión simultánea a múltiples destinos (YouTube, Twitch, Kick, **TikTok Live 9:16**, **YouTube Shorts 9:16**) con **Lienzo Vertical 1080×1920 nativo (`obs_canvas_t`)**, 3 modos de encuadre (*Centro Zoom*, *Completo Bandas*, *Dividido Cam + Juego*), encoder H.264 compartido y claves RTMP cifradas con DPAPI. |
| **Durian: Spark AI (Local / BYOK)** | Generador nativo de overlays HTML/CSS/JS por prompt conectados en vivo a los eventos SSE de Durian (chat, subs, alertas, Vibe Daemons), usando **Ollama local gratis** o **BYOK** (OpenAI, Gemini, OpenRouter, Claude, Custom con cifrado DPAPI) e inyección/recarga en 1 clic en OBS. |
| **Durian: Screen Draw (GPU)** | Dibujo y anotación en vivo sobre el directo mediante fuente nativa GPU `durian_screen_draw` (`GS_BGRA` sin latencia ni archivos temporales): lápiz, marcador, flecha, caja, círculo, modo láser (5s), pantalla completa (`ESC`) y atajos configurables en OBS. |
| **Durian: Estadísticas** | Panel visual nativo con tarjetas de tendencia, gráficos Donut y curva de audiencia con animaciones suaves y tooltips interactivos (`QPainter` + `QPropertyAnimation`). |
| **Durian: Game Overlays (+130)** | Galería visual nativa con mini-previews (`QPainter`), filtros por pack/tipo/orientación e inyección de `browser_source` en **1 clic** (`1920×1080` / `1080×1920`) directamente en la escena activa de `libobs`. |
| **Durian: Sorteos & Predicciones** | Sorteos por palabra clave (`!sorteo`) con selector aleatorio y predicciones binarias (`!1` / `!2`) con barra porcentual en vivo sobre el stream SSE compartido. |
| **Durian: Vibe Daemons (`VibeFrameTap`)** | Captura de baja latencia (`160×90 @ 2 FPS`) directa sobre `obs_get_video()` con medidor nativo en tiempo real de luminancia y delta de movimiento. |
| **Durian: Configuración & Tutorial Interactivo** | Asistente interactivo de primer arranque (Twitch Device Code, YouTube OAuth/API Key, inyección del Overlay de Durian en 1 clic, mapa de paneles y donaciones), importador de OBS, diagnóstico del motor local y actualizaciones en GitHub Releases. |

### Tema Oficial
- **Durian Obsidian** ([`Yami_DurianObsidian.ovt`](frontend/data/themes/Yami_DurianObsidian.ovt)): tema oscuro nativo Qt 6 diseñado para máxima legibilidad en sesiones largas de streaming.

---

## Compilación en Windows (x64)

### Requisitos previos
- **Visual Studio 2022** (toolset `v143`, C++ Desktop Development)
- **Windows 11 SDK** (`10.0.22621.0` o superior)
- **CMake 3.28+** y **Git**

### Compilar desde código fuente
```powershell
# 1. Configurar proyecto con el preset de Durian Studio
cmake --preset durian-windows-x64

# 2. Compilar OBS + durian-bridge (RelWithDebInfo)
cmake --build build_x64 --config RelWithDebInfo

# 3. Compilar solo el módulo nativo durian-bridge tras editar C++
cmake --build build_x64 --target durian-bridge --config RelWithDebInfo
```

### Lanzar en modo desarrollo
```powershell
.\run-durian-dev.ps1
```

---

## Transparencia Upstream y Licencia

**Durian Streaming Studio** es un trabajo derivado de **OBS Studio** (`obsproject/obs-studio`) distribuido bajo la licencia **GNU General Public License v2.0 o posterior (`GPL-2.0-or-later`)**.

- Todos los parches aplicados sobre el código upstream están documentados en [`DURIAN_PATCHES.md`](DURIAN_PATCHES.md).
- Consulta [`COPYING`](COPYING) para ver el texto completo de la licencia GPLv2+.
- Todos los derechos y créditos del motor base pertenecen al equipo y colaboradores de [OBS Project](https://obsproject.com/).
