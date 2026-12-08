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

- **100% Local-First:** Tus tokens (cifrados con AES-256-GCM), escenas, configuraciones, historial y estadísticas viven exclusivamente en tu máquina.
- **Módulos críticos en Qt 6 nativo (0% sobrecarga web):** Chat Transparente sobre juegos con click-through Win32, Acciones Rápidas, Feed de Actividad unificado (Twitch + YouTube), Multistream RTMP con encoder GPU compartido y comprobador de actualizaciones en GitHub.
- **Ecosistema de Overlays y Analítica integrado:** Más de **57 overlays** listos para usar con inyección en **1 clic** directamente como `Browser Source` en `libobs`, más panel de KPIs, sorteos, predicciones y chat multistream.
- **Migración sin fricción desde OBS Studio:** Importador integrado de escenas y perfiles existentes sin sobrescribir tu instalación original de OBS.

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

### Módulos 100% Nativos (C++ / Qt 6 / `libobs`)
| Módulo | Descripción |
| --- | --- |
| **Chat Transparente Nativo** | Ventana transparente per-pixel (`WA_TranslucentBackground` + `QPainter`) con 3 estilos (**Solo Texto Pro**, **Tarjetas Cristal**, **Compacto**), modo Click-Through Win32 (`Ctrl+Shift+T`), auto-ocultado y recepción SSE en tiempo real. |
| **Durian: Acciones Rápidas** | Edición rápida de título (Twitch + YouTube), comandos de moderación/directo en 1 clic, cambio directo de escenas `libobs`, grabación, Replay Buffer y toggle del chat transparente. |
| **Durian: Feed de Actividad (TW + YT)** | Feed unificado en tiempo real (follows, subs, bits, raids, superchats) con filtros por plataforma/evento y simulador integrado. |
| **Durian: Multistream RTMP** | Emisión simultánea a múltiples destinos (YouTube, Twitch, Kick, RTMP personalizado) **compartiendo el mismo encoder GPU** (`obs_encoder_t`, 0% carga extra de GPU) con estadísticas de tráfico y frames perdidos. |
| **Vibe Frame Tap** | Captura de baja latencia (`160×90 @ 2 FPS`) directa sobre `obs_get_video()` para efectos reactivos y daemons visuales. |
| **Importador de OBS & Onboarding** | Asistente de inicio rápido y migración segura desde OBS Studio sin tocar la configuración original. |
| **Actualizador GitHub Releases** | Comprobación silenciosa al arranque y manual desde *Herramientas → Durian: Buscar actualizaciones (GitHub)*. |

### Paneles Web integrados (CEF Docks)
- **+57 Overlays** con vista previa e inyección directa en 1 clic en la escena activa de `libobs`.
- **Estadísticas y KPIs** en directo, Dashboard de control, Chat Multistream, Sorteos, Predicciones y Configuración de cuentas (Twitch + YouTube).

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
