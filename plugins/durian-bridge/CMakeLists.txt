cmake_minimum_required(VERSION 3.28...3.30)

find_package(Qt6 REQUIRED Widgets Network Svg Multimedia)

add_library(durian-bridge MODULE)
add_library(OBS::durian-bridge ALIAS durian-bridge)

set(DURIAN_EDITION "standard" CACHE STRING "Durian Streaming Studio edition (standard, lite, beta)")
set(DURIAN_VERSION "0.9.0" CACHE STRING "Durian Streaming Studio version")

target_sources(
  durian-bridge
  PRIVATE
    src/durian-config.hpp
    src/durian-ui-kit.hpp
    src/durian-ui-kit.cpp
    src/durian-api-client.hpp
    src/durian-api-client.cpp
    src/engine-manager.hpp
    src/engine-manager.cpp
    src/multistream-manager.hpp
    src/multistream-manager.cpp
    src/vibe-frame-tap.hpp
    src/vibe-frame-tap.cpp
    src/scene-injector.hpp
    src/scene-injector.cpp
    src/dock-manager.hpp
    src/dock-manager.cpp
    src/obs-importer.hpp
    src/obs-importer.cpp
    src/transparent-chat.hpp
    src/transparent-chat.cpp
    src/tts-engine.hpp
    src/tts-engine.cpp
    src/quick-actions-dock.hpp
    src/quick-actions-dock.cpp
    src/activity-feed-dock.hpp
    src/activity-feed-dock.cpp
    src/chat-dock.hpp
    src/chat-dock.cpp
    src/commands-dock.hpp
    src/commands-dock.cpp
    src/config-dock.hpp
    src/config-dock.cpp
    src/giveaway-dock.hpp
    src/giveaway-dock.cpp
    src/prediction-dock.hpp
    src/prediction-dock.cpp
    src/overlays-dock.hpp
    src/overlays-dock.cpp
    src/vibe-dock.hpp
    src/vibe-dock.cpp
    src/multistream-dock.hpp
    src/multistream-dock.cpp
    src/stream-manager-dock.hpp
    src/stream-manager-dock.cpp
    src/stats-dock.hpp
    src/stats-dock.cpp
    src/github-updater.hpp
    src/github-updater.cpp
    src/onboarding-dialog.hpp
    src/onboarding-dialog.cpp
    src/plugin-main.cpp
)

target_compile_definitions(
  durian-bridge
  PRIVATE
    DURIAN_EDITION_STR="${DURIAN_EDITION}"
    DURIAN_VERSION_STR="${DURIAN_VERSION}"
    QT_ENABLE_STRICT_MODE_UP_TO=0xFF0000
)

target_link_libraries(
  durian-bridge
  PRIVATE
    OBS::frontend-api
    OBS::libobs
    Qt6::Widgets
    Qt6::Network
    Qt6::Svg
    Qt6::Multimedia
)

if(OS_WINDOWS)
  target_link_libraries(durian-bridge PRIVATE Crypt32 Ole32)
endif()

set_target_properties_obs(
  durian-bridge
  PROPERTIES
    FOLDER plugins/durian-bridge
    PREFIX ""
    AUTOMOC ON
)
