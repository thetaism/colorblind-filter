cmake_minimum_required(VERSION 3.20)
project(Win11ColorFiltersKWin LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(ECM 6.0 REQUIRED NO_MODULE)
list(APPEND CMAKE_MODULE_PATH ${ECM_MODULE_PATH})

include(KDEInstallDirs)
include(KDECMakeSettings)
include(KDECompilerSettings NO_POLICY_SCOPE)
include(ECMSetupQtPluginMacroNames)

ecm_setup_qtplugin_macro_names(
    JSON_ARG2
        KWIN_EFFECT_FACTORY
        KWIN_EFFECT_FACTORY_SUPPORTED
    JSON_ARG3
        KWIN_EFFECT_FACTORY_ENABLED
        KWIN_EFFECT_FACTORY_SUPPORTED_ENABLED
    CONFIG_CODE_VARIABLE
        PACKAGE_SETUP_KWIN_AUTOMOC_VARIABLES
)

find_package(Qt6 6.6 REQUIRED COMPONENTS
    Core
    Gui
    Widgets
    DBus
)

find_package(KF6 6.0 REQUIRED COMPONENTS
    Config
    CoreAddons
    GlobalAccel
    I18n
    KCMUtils
    WindowSystem
)

find_package(KWin REQUIRED)

# Auto-detect whether the installed KWin uses FragmentShaderInfo (Plasma 6.9 / master)
# or std::unique_ptr<GLShader> (Plasma 6.6 - 6.8.x stable).
set(KWIN_COLORFILTER_USE_SHADER_INFO 0)
find_path(KWIN_OFFSCREEN_INCLUDE_DIR "effect/offscreeneffect.h"
    PATH_SUFFIXES kwin
)
if(KWIN_OFFSCREEN_INCLUDE_DIR)
    file(STRINGS "${KWIN_OFFSCREEN_INCLUDE_DIR}/effect/offscreeneffect.h" _kwin_fsi_match
        REGEX "class .*FragmentShaderInfo"
    )
    if(_kwin_fsi_match)
        set(KWIN_COLORFILTER_USE_SHADER_INFO 1)
    endif()
endif()
message(STATUS "Win11ColorFilters: KWIN_COLORFILTER_USE_SHADER_INFO=${KWIN_COLORFILTER_USE_SHADER_INFO}")

# ---- KWin Effect Plugin ----
kcoreaddons_add_plugin(win11colorfilters
    SOURCES
        main.cpp
        win11colorfilters.cpp
        win11colorfilters.h
        win11colorfilters.qrc
        ${CMAKE_CURRENT_SOURCE_DIR}/../src/color_math.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../src/color_math.h
    INSTALL_NAMESPACE "kwin/effects/plugins"
)

target_include_directories(win11colorfilters PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../src
)

target_compile_definitions(win11colorfilters PRIVATE
    TRANSLATION_DOMAIN="win11colorfilters"
    KWIN_COLORFILTER_USE_SHADER_INFO=${KWIN_COLORFILTER_USE_SHADER_INFO}
)

target_link_libraries(win11colorfilters PRIVATE
    KWin::kwin
    Qt6::Core
    Qt6::Gui
    KF6::ConfigCore
    KF6::GlobalAccel
    KF6::I18n
)

# ---- System Settings Configuration Module (KCM) ----
kcoreaddons_add_plugin(kcm_win11colorfilters
    SOURCES
        kcm_win11colorfilters.cpp
        kcm_win11colorfilters.h
        ${CMAKE_CURRENT_SOURCE_DIR}/../src/color_math.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../src/color_math.h
    INSTALL_NAMESPACE "kwin/effects/configs"
)

target_include_directories(kcm_win11colorfilters PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../src
)

target_compile_definitions(kcm_win11colorfilters PRIVATE
    TRANSLATION_DOMAIN="win11colorfilters"
)

target_link_libraries(kcm_win11colorfilters PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::DBus
    KF6::ConfigCore
    KF6::I18n
    KF6::KCMUtils
)
