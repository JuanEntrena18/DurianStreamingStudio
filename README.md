<p align="center">
  <img src="docs/images/durian-logo.png" alt="Durian Streaming Studio Logo" width="152" />
</p>

<h1 align="center">Durian Streaming Studio</h1>

<p align="center">
  <strong>Estudio de streaming nativo, local-first y open-source sobre OBS Studio 33 (C++ / Qt 6 / libobs)</strong>
</p>

<p align="center">
  <a href="COPYING"><img src="https://img.shields.io/badge/License-GPL--2.0--or--later-22c55e?style=flat-square" alt="License: GPL-2.0-or-later" /></a>
  <img src="https://img.shields.io/badge/Engine-OBS%20Studio%2033%20%2B%20Qt%206-D4A72C?style=flat-square" alt="OBS Studio 33 + Qt 6" />
  <img src="https://img.shields.io/badge/Native%20Docks-16%20Qt%206%20(0%20CEF)-2EB67D?style=flat-square" alt="16 Native Qt 6 Docks" />
  <img src="https://img.shields.io/badge/Platform-Windows%20x64-4EA1F3?style=flat-square" alt="Windows x64" />
  <img src="https://img.shields.io/badge/Privacy-100%25%20Local--First-8E94A3?style=flat-square" alt="100% Local-First" />
</p>

---

## ¿Qué es Durian Streaming Studio?

**Durian Streaming Studio** es un fork open-source de [OBS Studio](https://obsproject.com/) diseñado como una **consola de broadcast completa en C++ / Qt 6 / `libobs`**. Reúne en una sola aplicación ligera todas las herramientas modernas para emitir en Twitch, YouTube Live, TikTok Live y Kick — **sin suscripciones, sin depender de servicios en la nube y con 0 docks CEF al arrancar**.

### Novedades destacadas
- **Durian Spark AI (Local / BYOK):** Genera overlays interactivos HTML/CSS/JS por prompt conectados en vivo a tus eventos de chat, subs, alertas y Vibe Daemons. Funciona gratis en local con **Ollama** o con tu propia API Key (**OpenAI, Google Gemini, OpenRouter, Anthropic Claude o endpoint personalizado**) cifrada con **Windows DPAPI**, con refinado iterativo, editor de código integrado e inyección/recarga en 1 clic en OBS.
- **Lienzo Vertical 9:16 nativo (`obs_canvas_t`):** Emite en **TikTok Live** y **YouTube Shorts** (`1080×1920`) al mismo tiempo que tu directo horizontal `16:9`, sin plugins externos. Incluye 3 modos de encuadre en vivo (*Centro Zoom*, *Completo Bandas* y *Dividido: Cam 40% + Juego 60%*) y encoder H.264 vertical compartido (NVENC / AMF / QSV / x264).
- **Screen Draw nativo GPU (`durian_screen_draw`):** Dibuja y anota en vivo sobre tu directo subiendo trazos directo a textura GPU `GS_BGRA` (0 archivos temporales, 0 CEF). Incluye lápiz, marcador, flecha, caja, círculo, modo láser (5s), pizarra 16:9 en el dock y modo pantalla completa (`ESC` para salir).
- **Audio Ducking en 1 clic:** Crea y ajusta en caliente un filtro `compressor_filter` con sidechain de tu micrófono sobre el audio de escritorio (presets *Suave*, *Estándar* y *Fuerte*).
- **Chat Transparente + Gestor de Voces TTS:** Ventana transparente per-pixel sobre juegos con modo *Click-Through* (`Ctrl+Shift+T`), catálogo de **10 voces neuronales Piper** instalables en 1 clic (ES-ES, ES-MX, ES-AR, EN-US, FR, DE), importación de modelos **`.onnx` propios** y selección de todas las voces **Windows SAPI5**.
- **Integración nativa con Elgato Stream Deck:** Instalación en 1 clic del plugin de Durian OBS (`com.cyberhautecouture.durian.sdPlugin`), generación e importación automática de `.streamDeckProfile` con tus escenas y fuentes de audio reales, medidores VU en tiempo real (`obs_volmeter_t`) en teclas y diales (Stream Deck+) y activación en 1 clic de `obs-websocket`.
- **Tutorial interactivo de primer arranque:** Guía paso a paso con conexión Twitch (*Device Code*), YouTube (*OAuth 2.0* / *API Key*), inyección del **Durian Overlay** en 1 clic, mapa interactivo que abre cada panel en OBS e importador seguro de escenas/perfiles desde OBS Studio.

---

## Arquitectura: 16 Paneles 100% Nativos en Qt 6

Toda la funcionalidad propia vive aislada en [`plugins/durian-bridge/`](plugins/durian-bridge/), compartiendo una única conexión HTTP/SSE (`DurianApiClient`), un sistema visual unificado **Broadcast Console** (`durian-ui-kit` + tema [`Yami_DurianObsidian.ovt`](frontend/data/themes/Yami_DurianObsidian.ovt)) y el motor local `durian-engine`.

| Módulo nativo | Qué hace |
| --- | --- |
| **Chat Transparente + Gestor TTS** | Overlay transparente per-pixel sobre juegos (`WA_TranslucentBackground` + `QPainter`), 3 estilos (*Solo Texto Pro*, *Tarjetas Cristal*, *Compacto*), modo juego click-through y motor TTS sin bloqueos (Piper local directo + catálogo + `.onnx` propios + Windows SAPI5). |
| **Durian: Gestor del Stream** | Tally `ON AIR`, telemetría en vivo (FPS, bitrate, frames perdidos, viewers), escenas, controles rápidos de Mic/Escritorio, **Audio Ducking en 1 clic** y edición de título + autocompletado de juegos/categorías de Twitch y YouTube. |
| **Durian: Spark AI (Local / BYOK)** | Generador de overlays HTML/CSS/JS por prompt con skill de diseño broadcast embebida, soporte Ollama local (autodetección de modelos) y BYOK cifrado con DPAPI, biblioteca local, editor de código y recarga en vivo en OBS. |
| **Durian: Multistream RTMP + 9:16** | Emisión simultánea a YouTube, Twitch, Kick, TikTok Live (9:16), YouTube Shorts (9:16) o RTMP personalizado. Comparte encoder GPU en 16:9, usa lienzo nativo `obs_canvas_t` en 9:16 y cifra todas las Stream Keys con **Windows DPAPI**. |
| **Durian: Screen Draw (GPU)** | Fuente GPU `durian_screen_draw` para anotar en tiempo real sobre la escena activa desde el dock o en pantalla completa transparente, con atajos configurables en OBS. |
| **Durian: Social Media (Bucle GPU)** | Alertas automáticas en bucle cada X segundos o minutos con 6 gráficos 3D integrados (Twitch, Prime, Twitter/X, YouTube) + importador de PNG propios, animaciones GPU a 60 FPS, 6 posiciones y texto `@usuario` opcional. |
| **Durian: Stream Deck** | Integración plug-and-play con Elgato Stream Deck: instalador del plugin en 1 clic, perfil `.streamDeckProfile` autogenerado con tus escenas/audio, medidores VU en vivo (`obs_volmeter_t`) en botones y diales, y configuración rápida de `obs-websocket`. |
| **Durian: Chat Multistream** | Chat unificado Twitch + YouTube (`QListView` Model/View) con filtros por plataforma, búsqueda, Super Chats destacados, menú contextual de moderación y barra de envío. |
| **Durian: Comandos** | Gestor CRUD de comandos personalizados (`!`) para Twitch y YouTube con variables dinámicas (`{user}`, `{game}`, `{uptime}`, `{viewers}`, `{count}`, `{random:1-100}`), alias, cooldowns, restricción *Solo mods*, prueba rápida e importación/exportación JSON. |
| **Durian: Acciones Rápidas** | Consola táctil estilo Stream Deck (`QPainter`) con bancos (*Todos / Directo / Chat / Escenas*), iconos vectoriales `Qt6::Svg`, control de emisión, grabación, Replay Buffer y moderación rápida. |
| **Durian: Game Overlays (+130)** | Galería visual con mini-previews (`QPainter`), filtros por pack, tipo y orientación, e inyección de `browser_source` en 1 clic (`1920×1080` o `1080×1920` automático). |
| **Durian: Feed de Actividad** | Historial unificado en tiempo real de follows, suscripciones, regalos, bits, Super Chats y raids con filtros y simulador integrado. |
| **Durian: Estadísticas** | Tarjetas de KPI con tendencia, gráficos Donut y curvas de audiencia animadas (`QPainter` + `QPropertyAnimation`) con tooltips interactivos. |
| **Durian: Sorteos** | Sorteos por palabra clave desde el chat con selector aleatorio y gestión de participantes en directo. |
| **Durian: Predicciones** | Predicciones binarias en vivo con barras porcentuales sobre el flujo SSE compartido. |
| **Durian: Vibe Daemons (`VibeFrameTap`)** | Captura de vídeo de ultra baja carga (`160×90 @ 2 FPS`) directo desde `obs_get_video()` con medidor en vivo de luminancia y movimiento. |
| **Durian: Configuración y Tutorial** | Conexión Twitch (*Device Code*) y YouTube (*OAuth 2.0* / *API Key*), diagnóstico del motor local, importador de escenas/perfiles de OBS Studio, tutorial interactivo y comprobador de releases en GitHub. |

---

## Atajos de teclado integrados

Todos los atajos se pueden personalizar desde **Ajustes → Atajos** en OBS:

- **`Ctrl + Shift + T`**: Alternar *Modo Juego (Click-Through)* del Chat Transparente.
- **Durian: Mostrar / Ocultar Chat Transparente** (configurable en OBS).
- **Durian: Activar / Salir Screen Draw en pantalla** (configurable en OBS; `ESC` para salir, `Ctrl+Z` deshacer, `C` limpiar).
- **Durian: Limpiar trazos de Screen Draw** (configurable en OBS).

---

## Seguridad y Privacidad (Local-First)

- **Claves cifradas localmente:** Las Stream Keys de Multistream y las API Keys BYOK de Durian Spark se cifran en reposo con **Windows DPAPI** (`CryptProtectData`), y los tokens de cuentas en `durian-engine` usan **AES-256-GCM**.
- **Bridge local protegido:** El servidor HTTP interno (`127.0.0.1:4466`) restringe CORS estrictamente a orígenes loopback y exige cabecera `x-local-token` en todas las operaciones `POST`.
- **Migración no destructiva:** El importador de OBS copia tus escenas y perfiles con respaldo previo sin modificar tu instalación original de OBS Studio.

---

## Compilación en Windows (x64)

### Requisitos previos
- **Visual Studio 2022** (toolset `v143`, *Desarrollo de escritorio con C++*)
- **Windows 11 SDK** (`10.0.22621.0` o superior)
- **CMake 3.28+** y **Git**

### Compilar desde código fuente
```powershell
# 1. Configurar el proyecto con el preset de Durian Studio
cmake --preset durian-windows-x64

# 2. Compilar OBS + durian-bridge (RelWithDebInfo)
cmake --build build_x64 --config RelWithDebInfo

# 3. Compilación rápida solo del plugin nativo tras editar C++
cmake --build build_x64 --target durian-bridge --config RelWithDebInfo -- /p:BuildProjectReferences=false
```

> En Windows, CMake despliega automáticamente en `build_x64/rundir/<Config>/bin/64bit/` los plugins de **Qt 6 Multimedia** (`windowsmediaplugin.dll`) y **Qt 6 TLS Schannel** (`qschannelbackend.dll`) necesarios para TTS y descargas HTTPS.

### Empaquetar build portable
```powershell
.\scripts\package-beta.ps1
```

---

## Apoya el desarrollo

Durian Streaming Studio es gratuito y de código abierto. Si te ayuda en tus directos, puedes apoyar el proyecto:

- **Buy Me a Coffee:** [buymeacoffee.com/jentrena](https://buymeacoffee.com/jentrena)
- **PayPal:** [paypal.me/jentrena](https://paypal.me/jentrena)
- **GitHub:** Deja una estrella en [JuanEntrena18/DurianStreamingStudio](https://github.com/JuanEntrena18/DurianStreamingStudio)

---

## Transparencia Upstream y Licencia

**Durian Streaming Studio** es un trabajo derivado de **OBS Studio** (`obsproject/obs-studio`) distribuido bajo la licencia **GNU General Public License v2.0 o posterior (`GPL-2.0-or-later`)**.

- Todos los parches aplicados sobre el código upstream están documentados en [`DURIAN_PATCHES.md`](DURIAN_PATCHES.md).
- Consulta [`COPYING`](COPYING) para ver el texto completo de la licencia GPLv2+.
- Todos los derechos y créditos del motor base pertenecen al equipo y colaboradores de [OBS Project](https://obsproject.com/).
