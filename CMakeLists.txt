cmake_minimum_required(VERSION 3.21)
project(Pulse VERSION 0.1.3 LANGUAGES CXX
        DESCRIPTION "Lightweight native system monitor for Perspicio OS")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

option(PULSE_BUILD_TESTS "Compilar os testes automáticos" ON)

find_package(Qt6 6.7 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2)
include(GNUInstallDirs)
qt_standard_project_setup(REQUIRES 6.7)
if(QT_KNOWN_POLICY_QTP0004)
    qt_policy(SET QTP0004 NEW)
endif()

# ---------- Leitura de /proc e /sys (sem interface) ----------
add_library(pulsecore STATIC
    src/core/reader.h src/core/reader.cpp
    src/core/basics.h src/core/basics.cpp
    src/core/processes.h src/core/processes.cpp
    src/core/hardware.h src/core/hardware.cpp
)
target_include_directories(pulsecore PUBLIC src)
target_compile_options(pulsecore PRIVATE -Wall -Wextra)
target_link_libraries(pulsecore PUBLIC Qt6::Core)

# ---------- Interface (módulo QML interno) ----------
qt_add_library(pulseui STATIC)
qt_add_qml_module(pulseui
    URI Pulse
    VERSION 1.0
    DEPENDENCIES QtQuick
    SOURCES
        src/app/collector.h src/app/collector.cpp
        src/app/format.h src/app/format.cpp
        src/app/historychart.h src/app/historychart.cpp
        src/app/monitor.h src/app/monitor.cpp
        src/app/processmodel.h src/app/processmodel.cpp
        src/app/settings.h src/app/settings.cpp
        src/app/glyphprovider.h src/app/glyphprovider.cpp
    QML_FILES
        qml/Main.qml
        qml/MainMenu.qml
        qml/controls/Card.qml
        qml/controls/Glyph.qml
        qml/controls/IconButton.qml
        qml/controls/Label.qml
        qml/controls/Meter.qml
        qml/controls/Page.qml
        qml/controls/ValueRow.qml
        qml/pages/OverviewPage.qml
        qml/pages/ProcessesPage.qml
        qml/pages/PerformancePage.qml
        qml/pages/StoragePage.qml
        qml/pages/SystemPage.qml
)
qt_add_resources(pulseui icons PREFIX "/pulse/icons" BASE assets/icons FILES assets/icons/pulse.svg)
target_include_directories(pulseui PUBLIC src src/app)
target_compile_definitions(pulseui PUBLIC PULSE_VERSION="${PROJECT_VERSION}")
target_compile_options(pulseui PRIVATE -Wall -Wextra)
target_link_libraries(pulseui PUBLIC pulsecore Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::QuickControls2)

# ---------- Aplicativo ----------
# A aparência vem do módulo Perspicio.UI (qml6-module-perspicio-ui), instalado no sistema.
qt_add_executable(pulse src/main.cpp)
target_link_libraries(pulse PRIVATE pulseui pulseuiplugin)

# ---------- Instalação ----------
install(TARGETS pulse RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES data/pulse.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES data/org.perspicioos.pulse.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
install(FILES assets/icons/pulse.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)

# ---------- Testes ----------
if(PULSE_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
