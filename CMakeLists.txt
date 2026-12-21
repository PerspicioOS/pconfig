cmake_minimum_required(VERSION 3.21)
project(PConfig VERSION 0.1.1 LANGUAGES CXX
        DESCRIPTION "Perspicio Configuration - settings, maintenance and updates for Perspicio OS")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

option(PCONFIG_BUILD_TESTS "Compilar os testes automáticos" ON)
# A pasta de testes é opcional: sem ela, o aplicativo compila do mesmo jeito
if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/CMakeLists.txt")
    set(PCONFIG_BUILD_TESTS OFF)
endif()

find_package(Qt6 6.7 REQUIRED COMPONENTS Core Gui DBus Qml Quick QuickControls2)
find_package(KF6Config 6.0 REQUIRED)        # configurações do KDE
find_package(KF6Service 6.0 REQUIRED)       # aplicativos instalados e padrões
find_package(ZLIB REQUIRED)                 # histórico compactado do APT
find_path(PULSE_INCLUDE_DIR pulse/pulseaudio.h REQUIRED)    # só os cabeçalhos: a libpulse é carregada sob demanda
include(GNUInstallDirs)
qt_standard_project_setup(REQUIRES 6.7)
if(QT_KNOWN_POLICY_QTP0004)
    qt_policy(SET QTP0004 NEW)
endif()

set(PCONFIG_HELPER "${CMAKE_INSTALL_FULL_LIBEXECDIR}/pconfig/apt-periodic")

qt_add_library(pconfigui STATIC)
set_source_files_properties(qml/controls/Modal.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
qt_add_qml_module(pconfigui
    URI PConfig
    VERSION 1.0
    DEPENDENCIES QtQuick
    SOURCES
        src/core/bus.h src/core/bus.cpp src/core/kdeconfig.h
        src/app/app.h src/app/app.cpp src/app/glyphprovider.h src/app/glyphprovider.cpp src/app/instance.h
        src/modules/system.h src/modules/system.cpp
        src/modules/appearance.h src/modules/appearance.cpp
        src/modules/network.h src/modules/network.cpp
        src/modules/bluetooth.h src/modules/bluetooth.cpp
        src/modules/audio.h src/modules/audio.cpp
        src/modules/screens.h src/modules/screens.cpp
        src/modules/input.h src/modules/input.cpp
        src/modules/power.h src/modules/power.cpp
        src/modules/applications.h src/modules/applications.cpp
        src/modules/privacy.h src/modules/privacy.cpp
        src/modules/users.h src/modules/users.cpp
        src/modules/region.h src/modules/region.cpp
        src/updates/packagekit.h src/updates/packagekit.cpp
        src/updates/apthistory.h src/updates/apthistory.cpp
        src/updates/classify.h src/updates/classify.cpp
        src/updates/reboot.h src/updates/reboot.cpp
        src/updates/recovery.h src/updates/recovery.cpp
        src/updates/updates.h src/updates/updates.cpp
    QML_FILES
        qml/Main.qml qml/SearchIndex.qml qml/SearchResults.qml
        qml/controls/Card.qml qml/controls/Choice.qml qml/controls/Confirm.qml qml/controls/Field.qml
        qml/controls/Glyph.qml qml/controls/IconButton.qml qml/controls/Info.qml qml/controls/KdeLink.qml
        qml/controls/Label.qml qml/controls/Modal.qml qml/controls/Note.qml qml/controls/PackageList.qml
        qml/controls/Page.qml qml/controls/Picker.qml qml/controls/Selector.qml qml/controls/Setting.qml
        qml/controls/Sheet.qml qml/controls/Slide.qml qml/controls/Switch.qml qml/controls/Toggle.qml
        qml/pages/SystemPage.qml qml/pages/AppearancePage.qml qml/pages/NetworkPage.qml qml/pages/BluetoothPage.qml
        qml/pages/SoundPage.qml qml/pages/DisplayPage.qml qml/pages/InputPage.qml qml/pages/PowerPage.qml
        qml/pages/AppsPage.qml qml/pages/PrivacyPage.qml qml/pages/UsersPage.qml qml/pages/RegionPage.qml
        qml/pages/UpdatesPage.qml qml/pages/AboutPage.qml
)
qt_add_resources(pconfigui icons PREFIX "/pconfig/icons" BASE assets/icons FILES assets/icons/pconfig.svg)
target_include_directories(pconfigui PUBLIC src src/app src/modules src/updates ${PULSE_INCLUDE_DIR})
target_compile_definitions(pconfigui PUBLIC PCONFIG_VERSION="${PROJECT_VERSION}" PCONFIG_HELPER="${PCONFIG_HELPER}")
target_compile_options(pconfigui PRIVATE -Wall -Wextra)
target_link_libraries(pconfigui PUBLIC Qt6::Core Qt6::Gui Qt6::DBus Qt6::Qml Qt6::Quick Qt6::QuickControls2
                                       KF6::ConfigCore KF6::ConfigGui KF6::Service ZLIB::ZLIB crypt)

# A aparência vem do módulo Perspicio.UI (qml6-module-perspicio-ui), instalado no sistema
qt_add_executable(pconfig src/main.cpp)
target_link_libraries(pconfig PRIVATE pconfigui pconfiguiplugin)

# Única peça que roda como administrador, só pelo pkexec e sem Qt
add_executable(apt-periodic src/helper/apt-periodic.cpp)
set_target_properties(apt-periodic PROPERTIES AUTOMOC OFF)
target_compile_options(apt-periodic PRIVATE -Wall -Wextra)

configure_file(data/org.perspicioos.pconfig.policy.in org.perspicioos.pconfig.policy @ONLY)

install(TARGETS pconfig RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(TARGETS apt-periodic RUNTIME DESTINATION ${CMAKE_INSTALL_LIBEXECDIR}/pconfig)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/org.perspicioos.pconfig.policy DESTINATION ${CMAKE_INSTALL_DATADIR}/polkit-1/actions)
install(FILES data/pconfig.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES assets/icons/pconfig.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)

enable_testing()
if(PCONFIG_BUILD_TESTS)
    add_subdirectory(tests)
endif()
