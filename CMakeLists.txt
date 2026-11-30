cmake_minimum_required(VERSION 3.22)

project(LatexLiveEditor VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Widgets)

set(LATEX_LIVE_POPPLER_TARGET "")
set(LATEX_LIVE_POPPLER_ROOT "$ENV{POPPLER_QT6_ROOT}")

if(LATEX_LIVE_POPPLER_ROOT)
    find_path(LATEX_LIVE_POPPLER_INCLUDE_DIR
        NAMES poppler-qt6.h
        PATHS "${LATEX_LIVE_POPPLER_ROOT}/include/poppler/qt6"
        NO_DEFAULT_PATH)
    find_library(LATEX_LIVE_POPPLER_LIBRARY
        NAMES poppler-qt6
        PATHS "${LATEX_LIVE_POPPLER_ROOT}/lib64" "${LATEX_LIVE_POPPLER_ROOT}/lib"
        NO_DEFAULT_PATH)

    if(LATEX_LIVE_POPPLER_INCLUDE_DIR AND LATEX_LIVE_POPPLER_LIBRARY)
        add_library(latex-live-poppler-qt6 UNKNOWN IMPORTED)
        set_target_properties(latex-live-poppler-qt6 PROPERTIES
            IMPORTED_LOCATION "${LATEX_LIVE_POPPLER_LIBRARY}"
            INTERFACE_INCLUDE_DIRECTORIES "${LATEX_LIVE_POPPLER_INCLUDE_DIR}")
        set(LATEX_LIVE_POPPLER_TARGET latex-live-poppler-qt6)
    endif()
endif()

find_package(PkgConfig QUIET)

if(NOT LATEX_LIVE_POPPLER_TARGET AND PkgConfig_FOUND)
    pkg_check_modules(POPPLER_QT6 QUIET IMPORTED_TARGET poppler-qt6)
    if(POPPLER_QT6_FOUND)
        set(LATEX_LIVE_POPPLER_TARGET PkgConfig::POPPLER_QT6)
    endif()
endif()

if(NOT LATEX_LIVE_POPPLER_TARGET)
    find_package(unofficial-poppler CONFIG QUIET)
    if(TARGET unofficial::poppler::qt6)
        set(LATEX_LIVE_POPPLER_TARGET unofficial::poppler::qt6)
    elseif(TARGET Poppler::Qt6)
        set(LATEX_LIVE_POPPLER_TARGET Poppler::Qt6)
    else()
        message(FATAL_ERROR
            "Could not find poppler-qt6. Install it via vcpkg (poppler[qt]) "
            "or your system package manager (for example libpoppler-qt6-dev).")
    endif()
endif()

add_executable(latex-live-editor
    src/main.cpp
    src/MainWindow.h
    src/MainWindow.cpp
    src/LatexEditor.h
    src/LatexEditor.cpp
    src/LatexHighlighter.h
    src/LatexHighlighter.cpp
    src/PdfViewer.h
    src/PdfViewer.cpp
    src/CompilerManager.h
    src/CompilerManager.cpp
    src/Theme.h
    src/Theme.cpp
)

target_include_directories(latex-live-editor PRIVATE src)
target_link_libraries(latex-live-editor
    PRIVATE
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
        ${LATEX_LIVE_POPPLER_TARGET}
)

if(WIN32)
    set_target_properties(latex-live-editor PROPERTIES WIN32_EXECUTABLE TRUE)
endif()

include(GNUInstallDirs)
install(TARGETS latex-live-editor RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
