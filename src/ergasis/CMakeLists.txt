cmake_minimum_required(VERSION 3.21)
project(ergasis VERSION 0.4.2 LANGUAGES CXX)

find_package(Qt6 6.8 REQUIRED COMPONENTS Quick QuickControls2)
option(ERGASIS_FETCH_YAML_CPP "Build yaml-cpp from its release source" OFF)
if(ERGASIS_FETCH_YAML_CPP)
    include(FetchContent)
    if(CMAKE_VERSION VERSION_GREATER_EQUAL "4.0" AND NOT DEFINED CMAKE_POLICY_VERSION_MINIMUM)
        set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
    endif()
    set(YAML_CPP_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(YAML_CPP_BUILD_TOOLS OFF CACHE BOOL "" FORCE)
    set(YAML_CPP_INSTALL OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(yaml_cpp
        GIT_REPOSITORY https://github.com/jbeder/yaml-cpp.git
        GIT_TAG 0.8.0
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(yaml_cpp)
else()
    find_package(yaml-cpp 0.8 CONFIG REQUIRED)
endif()

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
if(MSVC)
    add_compile_options(/utf-8)
endif()

set(ergasis_desktop_sources card.cpp card.hpp workspace.cpp workspace.hpp workspace_diff.cpp workspace_changes.cpp workspace_capture.cpp workspace_watch.cpp workspace_remove.cpp project.cpp ergasis.qrc)
set(ergasis_icon_source "${CMAKE_CURRENT_SOURCE_DIR}/../../design/assets/ergasis/helmet-phalanx.png")
qt_add_executable(ergasis MACOSX_BUNDLE WIN32 main.cpp ${ergasis_desktop_sources})
if(WIN32)
    enable_language(RC)
    set(ergasis_windows_icon "${CMAKE_CURRENT_SOURCE_DIR}/../../design/assets/ergasis/ergasis.ico")
    configure_file(ergasis.rc.in ergasis.rc @ONLY)
    set_source_files_properties("${CMAKE_CURRENT_BINARY_DIR}/ergasis.rc" PROPERTIES
        OBJECT_DEPENDS "${ergasis_windows_icon}")
    target_sources(ergasis PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/ergasis.rc")
elseif(APPLE)
    set(ergasis_icon_script "${CMAKE_CURRENT_SOURCE_DIR}/make-macos-icon.sh")
    set(ergasis_icon "${CMAKE_CURRENT_BINARY_DIR}/ergasis.icns")
    add_custom_command(
        OUTPUT "${ergasis_icon}"
        COMMAND /bin/sh "${ergasis_icon_script}" "${ergasis_icon_source}" "${ergasis_icon}"
        DEPENDS "${ergasis_icon_script}" "${ergasis_icon_source}"
        VERBATIM
    )
    set_source_files_properties("${ergasis_icon}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    target_sources(ergasis PRIVATE "${ergasis_icon}")
    set_target_properties(ergasis PROPERTIES
        MACOSX_BUNDLE_ICON_FILE ergasis.icns
        MACOSX_BUNDLE_GUI_IDENTIFIER local.taxis.ergasis
        MACOSX_BUNDLE_BUNDLE_NAME Ergasis
        MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
        INSTALL_RPATH "@executable_path/../Frameworks"
    )
endif()
qt_add_qml_module(ergasis
    URI Ergasis
    RESOURCE_PREFIX /ergasis
    NO_RESOURCE_TARGET_PATH
    QML_FILES Main.qml BoardPlanningDrag.qml BoardDraggingPreview.qml BoardLaneList.qml Card.qml ActionMenu.qml LinkMenu.qml ReviewGallery.qml ReviewReport.qml ProjectRemovalDialog.qml
)
target_compile_features(ergasis PRIVATE cxx_std_20)
target_link_libraries(ergasis PRIVATE Qt6::Quick Qt6::QuickControls2 yaml-cpp::yaml-cpp)
add_executable(ergasis-cli cli.cpp project.cpp)
target_compile_features(ergasis-cli PRIVATE cxx_std_20)
target_link_libraries(ergasis-cli PRIVATE Qt6::Core Qt6::Gui yaml-cpp::yaml-cpp)
if(APPLE)
    set_target_properties(ergasis-cli PROPERTIES INSTALL_RPATH "@executable_path/../Ergazis.app/Contents/Frameworks")
elseif(UNIX)
    set_target_properties(ergasis ergasis-cli PROPERTIES INSTALL_RPATH "$ORIGIN/../lib")
endif()

option(ERGASIS_BUILD_DESKTOP_TESTS "Build the native desktop regression executable" OFF)
if(ERGASIS_BUILD_DESKTOP_TESTS)
    find_package(Qt6 6.8 REQUIRED COMPONENTS Test)
    add_executable(ergasis-smoke tests/desktop_smoke.cpp tests/project_unread.cpp tests/project_mark_read.cpp tests/project_remove.cpp tests/local_unread.cpp ${ergasis_desktop_sources})
    target_compile_definitions(ergasis-smoke PRIVATE ERGASIS_TEST_FAULTS)
    target_include_directories(ergasis-smoke PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_compile_features(ergasis-smoke PRIVATE cxx_std_20)
    target_link_libraries(ergasis-smoke PRIVATE Qt6::Quick Qt6::QuickControls2 Qt6::Test yaml-cpp::yaml-cpp)
    if(APPLE)
        target_link_libraries(ergasis-smoke PRIVATE "-lobjc")
    endif()
    qt_add_resources(ergasis-smoke "desktop_test_qml"
        PREFIX "/ergasis"
        FILES Main.qml BoardPlanningDrag.qml BoardDraggingPreview.qml BoardLaneList.qml Card.qml ActionMenu.qml LinkMenu.qml ReviewGallery.qml ReviewReport.qml ProjectRemovalDialog.qml
    )
endif()

if(APPLE)
    # Deploy Qt under the build bundle name, then publish the completed pair.
    install(CODE [[
        set(ergasis_install_prefix "${CMAKE_INSTALL_PREFIX}")
        string(RANDOM LENGTH 12 stage_suffix)
        set(CMAKE_INSTALL_PREFIX "${CMAKE_INSTALL_PREFIX}/.ergasis-install-${stage_suffix}")
    ]])
endif()
install(TARGETS ergasis BUNDLE DESTINATION . RUNTIME DESTINATION bin)
install(TARGETS ergasis-cli RUNTIME DESTINATION bin)
option(ERGASIS_DEPLOY_QT "Bundle Qt instead of using the system Qt runtime" ON)
if(ERGASIS_DEPLOY_QT)
    if(APPLE)
        # macdeployqt can miss the image decoder for SVG assets referenced
        # only from QML, even when the QtSvg library is already bundled.
        find_package(Qt6 6.8 REQUIRED COMPONENTS Svg)
        target_link_libraries(ergasis PRIVATE Qt6::Svg)
        install(FILES "$<TARGET_FILE:Qt6::QSvgPlugin>"
                DESTINATION ergasis.app/Contents/PlugIns/imageformats)
    endif()
    qt_generate_deploy_qml_app_script(TARGET ergasis OUTPUT_SCRIPT deploy_script
        NO_UNSUPPORTED_PLATFORM_ERROR
    )
    install(SCRIPT ${deploy_script})
endif()
if(APPLE AND ERGASIS_DEPLOY_QT)
    install(CODE [[
        execute_process(COMMAND /usr/bin/codesign --force --sign -
            "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/bin/ergasis-cli" COMMAND_ERROR_IS_FATAL ANY)
        execute_process(COMMAND /usr/bin/codesign --force --deep --sign -
            "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/ergasis.app" COMMAND_ERROR_IS_FATAL ANY)
    ]])
endif()
if(APPLE)
    install(CODE "include(\"${CMAKE_CURRENT_SOURCE_DIR}/publish-macos-bundle.cmake\")")
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    install(FILES ergasis.desktop DESTINATION share/applications)
    install(FILES "${ergasis_icon_source}"
        DESTINATION share/pixmaps RENAME ergasis.png)
    if(NOT ERGASIS_DEPLOY_QT)
        set(CPACK_GENERATOR DEB)
        set(CPACK_PACKAGE_NAME "ergasis")
        set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
        set(CPACK_PACKAGING_INSTALL_PREFIX "/usr")
        set(CPACK_DEBIAN_PACKAGE_MAINTAINER "Taxis")
        set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
        set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
        string(JOIN ", " CPACK_DEBIAN_PACKAGE_DEPENDS
            qt6-qpa-plugins qt6-svg-plugins
            qml6-module-qtqml qml6-module-qtqml-models qml6-module-qtqml-workerscript
            qml6-module-qtquick qml6-module-qtquick-window qml6-module-qtquick-controls
            qml6-module-qtquick-templates qml6-module-qtquick-layouts qml6-module-qtquick-dialogs
            qml6-module-qtquick-shapes qml6-module-qt-labs-folderlistmodel
        )
        include(CPack)
    endif()
endif()
