cmake_minimum_required(VERSION 3.28...3.30)

find_package(Qt6 REQUIRED Widgets Network)

add_library(durian-bridge MODULE)
add_library(OBS::durian-bridge ALIAS durian-bridge)

set(DURIAN_EDITION "standard" CACHE STRING "Durian Streaming Studio edition (standard, lite, beta)")
set(DURIAN_VERSION "0.9.0" CACHE STRING "Durian Streaming Studio version")

target_sources(
  durian-bridge
  PRIVATE
    src/durian-config.hpp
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
    src/quick-actions-dock.hpp
    src/quick-actions-dock.cpp
    src/activity-feed-dock.hpp
    src/activity-feed-dock.cpp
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

target_include_directories(
  durian-bridge
  PRIVATE
    "${CMAKE_SOURCE_DIR}/plugins/obs-browser/panel"
)

target_compile_definitions(
  durian-bridge
  PRIVATE
    DURIAN_EDITION_STR="${DURIAN_EDITION}"
    DURIAN_VERSION_STR="${DURIAN_VERSION}"
)

target_link_libraries(
  durian-bridge
  PRIVATE
    OBS::frontend-api
    OBS::libobs
    Qt6::Widgets
    Qt6::Network
)

set_target_properties_obs(
  durian-bridge
  PROPERTIES
    FOLDER plugins/durian-bridge
    PREFIX ""
    AUTOMOC ON
)
