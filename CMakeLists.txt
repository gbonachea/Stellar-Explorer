cmake_minimum_required(VERSION 3.21)
project(StellarExplorer VERSION 2.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# Usar la instalación de Qt en /opt/qt (p.ej. 6.11) si el usuario no indicó otra.
# Se elige la versión más alta disponible.
if(NOT CMAKE_PREFIX_PATH)
    file(GLOB _stellar_qt_candidates "/opt/qt/*/gcc_64")
    if(_stellar_qt_candidates)
        list(SORT _stellar_qt_candidates)
        list(REVERSE _stellar_qt_candidates)
        list(GET _stellar_qt_candidates 0 CMAKE_PREFIX_PATH)
        message(STATUS "Usando Qt de: ${CMAKE_PREFIX_PATH}")
    endif()
endif()

find_package(Qt6 6.10 REQUIRED COMPONENTS Core Widgets QuickWidgets)

set(SOURCES
    src/main.cpp
    src/mainwindow.cpp
    src/filetab.cpp
    src/breadcrumbs.cpp
    src/fileopworker.cpp
    src/configdialog.cpp
    src/destinationdialog.cpp
    src/stellardialogs.cpp
    src/utils.cpp
    src/terminallauncher.cpp
    src/quickexplorer.cpp
)

set(HEADERS
    src/mainwindow.h
    src/filetab.h
    src/breadcrumbs.h
    src/fileopworker.h
    src/configdialog.h
    src/destinationdialog.h
    src/stellardialogs.h
    src/utils.h
    src/quickexplorer.h
)

add_executable(${PROJECT_NAME} ${SOURCES} ${HEADERS} resources.qrc)

target_link_libraries(${PROJECT_NAME}
    Qt6::Core
    Qt6::Widgets
    Qt6::QuickWidgets
)

# Instalar el binario
install(TARGETS ${PROJECT_NAME} DESTINATION bin)
# Instalar temas CSS
install(FILES themes.css DESTINATION share/${PROJECT_NAME})
# Instalar icono del sistema para el .desktop
install(FILES icons/StellarExplorer.png DESTINATION share/icons/hicolor/256x256/apps RENAME ${PROJECT_NAME}.png)
install(FILES StellarExplorer.desktop DESTINATION share/applications)
install(FILES LICENSE DESTINATION share/doc/stellarexplorer RENAME copyright)

set(CPACK_PACKAGE_NAME "stellarexplorer")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Stellar Explorer, gestor de archivos para Linux")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_GENERATOR "DEB")
set(CPACK_PACKAGING_INSTALL_PREFIX "/usr")
set(CPACK_DEBIAN_PACKAGE_MAINTAINER "Stellar Explorer")
set(CPACK_DEBIAN_PACKAGE_SECTION "utils")
set(CPACK_DEBIAN_FILE_NAME "DEB-DEFAULT")
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
set(CPACK_DEBIAN_PACKAGE_DEPENDS
    "qt6-qpa-plugins, qt6-svg-plugins, qml6-module-qtquick (>= 6.10), qml6-module-qtqml, qml6-module-qtqml-models, qml6-module-qtqml-workerscript"
)
set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "qt6-wayland")
include(CPack)
