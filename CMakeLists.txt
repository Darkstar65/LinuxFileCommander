cmake_minimum_required(VERSION 3.16)

project(LinuxFileCommander VERSION 1.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Multimedia MultimediaWidgets Sql LinguistTools Svg)


set(PROJECT_SOURCES
    main.cpp
    MainWindow.h
    MainWindow.cpp
    FilePane.h
    FilePane.cpp
    FileWorker.h
    FileWorker.cpp
    MediaDetector.h
    MediaDetector.cpp
    SearchDialog.h
    SearchDialog.cpp
    ImageViewerDialog.h
    ImageViewerDialog.cpp
    VideoViewerDialog.h
    VideoViewerDialog.cpp
    ImageConverterDialog.h
    ImageConverterDialog.cpp
    DuplicateFinderDialog.h
    DuplicateFinderDialog.cpp
    ShutdownTimerDialog.h
    ShutdownTimerDialog.cpp
    AddressBookDialog.h
    AddressBookDialog.cpp
    NetworkConnectDialog.h
    NetworkConnectDialog.cpp
    TerminalWidget.h
    TerminalWidget.cpp
    resources.qrc
)

set(TS_FILES
    translations/lfc_de.ts
    translations/lfc_en.ts
    translations/lfc_fr.ts
    translations/lfc_es.ts
    translations/lfc_zh_CN.ts
    translations/lfc_ja.ts
)

add_executable(LinuxFileCommander ${PROJECT_SOURCES})

qt6_add_lrelease(LinuxFileCommander
    TS_FILES ${TS_FILES}
    QM_FILES_OUTPUT_VARIABLE QM_FILES
)

qt6_add_resources(LinuxFileCommander "translations"
    PREFIX "/i18n"
    BASE "${CMAKE_CURRENT_BINARY_DIR}"
    FILES ${QM_FILES}
)

target_link_libraries(LinuxFileCommander PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Multimedia
    Qt6::MultimediaWidgets
    Qt6::Sql
    Qt6::Svg
)

# Installationsziele für das .deb-Paket
install(TARGETS LinuxFileCommander
    RUNTIME DESTINATION bin
)

install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/appicon.svg"
    DESTINATION share/icons/hicolor/scalable/apps
    RENAME linux-filecommander.svg
)

install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/linux-filecommander.desktop"
    DESTINATION share/applications
)

# CPack-Konfiguration für Debian / Ubuntu / Linux Mint (.deb)
set(CPACK_GENERATOR "DEB")
set(CPACK_PACKAGE_PROJECT_NAME "linux-filecommander")
set(CPACK_PACKAGE_NAME "linux-filecommander")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Dual-pane file manager for Linux with C++17 and Qt 6")
set(CPACK_PACKAGE_MAINTAINER "Andy <andy@localhost>")
set(CPACK_PACKAGE_CONTACT "Andy <andy@localhost>")
set(CPACK_DEBIAN_PACKAGE_SECTION "utils")
set(CPACK_DEBIAN_PACKAGE_PRIORITY "optional")
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
set(CPACK_DEBIAN_PACKAGE_DEPENDS "libqt6sql6-sqlite, ffmpeg, zip, unzip,libqt6svg6")

include(CPack)

