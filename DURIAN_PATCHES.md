# Durian Streaming Studio — Upstream Patch Log (`DURIAN_PATCHES.md`)

Este archivo documenta **todos los cambios realizados sobre `obsproject/obs-studio`** para mantener sincronizaciones limpias con `upstream` (`git fetch upstream && git merge upstream/master`) y garantizar cumplimiento total de la licencia **GPL-2.0-or-later**.

## Regla de Oro del Fork
- El 90%+ del código propio vive aislado en:
  - `plugins/durian-bridge/` (Plugin C++ nativo de integración con `libobs`, 11 Docks 100% Qt 6 nativos con `Qt6::Svg` y 0 docks CEF, Sidecar Engine, Multistream RTMP con DPAPI y Chat Transparente).
  - `branding/` (Iconografía, scripts de instalador y activos de marca de Durian Streaming Studio).
  - `durian-engine/` (Backend Fastify + Frontend React + +57 Game Overlays de StreamDaemon).

## Parches Mínimos sobre Upstream
1. `frontend/cmake/windows/obs.rc.in`: Metadatos de versión de Windows (`ProductName = "Durian Streaming Studio"`, `CompanyName = "Cyber Haute Couture"`, atribución explícita `OBS Project Contributors (GPL-2.0-or-later)`).
2. `frontend/cmake/windows/obs-studio.ico`: Sustituido por el icono oficial de Durian Streaming Studio (`branding/durian.ico`) para respetar las marcas registradas de OBS Project.
3. `plugins/CMakeLists.txt`: Añadida 1 línea `add_core_module(durian-bridge PLATFORMS WINDOWS MACOS LINUX WITH_MESSAGE)`.
4. `frontend/data/themes/Yami_DurianObsidian.ovt`: Tema nativo Qt 6 **Durian Obsidian** (variante de Yami con paleta obsidiana/violeta/cian).

## Licencia
Durian Streaming Studio se distribuye bajo **GNU General Public License v2.0 or later (`GPL-2.0-or-later`)**, conservando íntegramente `COPYING` y los avisos de copyright originales de OBS Project Contributors.
