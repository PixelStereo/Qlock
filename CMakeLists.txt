cmake_minimum_required(VERSION 3.21)
set(PXS_QT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/pxs-qt" CACHE PATH "PXS-Qt checkout")
include(cmake/Version.cmake)
project(Qlock VERSION ${QLOCK_VERSION_NUMERIC} LANGUAGES CXX)
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/application.json"
    "{\"name\":\"${QLOCK_APP_NAME}\",\"version\":\"${QLOCK_VERSION}\"}\n")

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets Network)
set(PXS_CORE_BUILD_RTMIDI ON CACHE BOOL "Build the MIDI backend")
set(PXS_CORE_DIR "${PXS_QT_DIR}/third_party/pxs-core" CACHE PATH "PXS-Core checkout")
add_subdirectory("${PXS_CORE_DIR}" pxs-core EXCLUDE_FROM_ALL)
add_subdirectory("${PXS_QT_DIR}" pxs-qt EXCLUDE_FROM_ALL)
# The icon: the .icns in the bundle's Resources, the .ico in the Windows executable
set(QLOCK_ICON packaging/qlock.icns)
set_source_files_properties(${QLOCK_ICON} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
if(WIN32)
    configure_file(packaging/qlock.rc.in "${CMAKE_BINARY_DIR}/qlock.rc" @ONLY)
    set(QLOCK_ICON "${CMAKE_BINARY_DIR}/qlock.rc")
endif()

qt_add_executable(Qlock MACOSX_BUNDLE WIN32 ${QLOCK_ICON} src/main.cpp src/logo.cpp src/logo.hpp)
target_compile_features(Qlock PRIVATE cxx_std_20)
target_compile_definitions(Qlock PRIVATE QLOCK_VERSION="${QLOCK_VERSION}" QLOCK_NAME="${QLOCK_APP_NAME}")
target_link_libraries(Qlock PRIVATE pxs::appmenu pxs::scenario pxs::app)
set_target_properties(Qlock PROPERTIES
    OUTPUT_NAME "${QLOCK_APP_NAME}"
    MACOSX_BUNDLE_GUI_IDENTIFIER com.pixelstereo.qlock
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_ICON_FILE qlock.icns
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/packaging/Info.plist.in")
install(TARGETS Qlock BUNDLE DESTINATION . RUNTIME DESTINATION bin)

# The application icons, painted from the logo: cmake --build build --target make_icons && ./make_icons packaging/
add_executable(make_icons EXCLUDE_FROM_ALL "${PXS_QT_DIR}/tools/make_icons.cpp" src/logo.cpp)
target_include_directories(make_icons PRIVATE src)
target_compile_definitions(make_icons PRIVATE PXS_ICON_NAME="qlock")
target_link_libraries(make_icons PRIVATE Qt6::Gui)

include(CTest)
if(BUILD_TESTING)
    target_compile_definitions(Qlock PRIVATE QLOCK_TESTS)
    add_test(NAME qlock_oscquery_load COMMAND Qlock --smoke-test --oscquery-load)
    set_tests_properties(qlock_oscquery_load PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen SKIP_RETURN_CODE 77 TIMEOUT 25)
    add_test(NAME qlock_preset_fades COMMAND Qlock --smoke-test --preset-fades)
    set_tests_properties(qlock_preset_fades PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen TIMEOUT 20)
    add_test(NAME qlock_smoke COMMAND Qlock --smoke-test)
    set_tests_properties(qlock_smoke PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
    add_executable(qlock_document test/document.cpp)
    target_compile_features(qlock_document PRIVATE cxx_std_20)
    target_link_libraries(qlock_document PRIVATE pxs::scenario pxs::app)
    add_test(NAME qlock_document COMMAND qlock_document)
    set_tests_properties(qlock_document PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
    add_executable(qlock_session test/session.cpp)
    target_compile_features(qlock_session PRIVATE cxx_std_20)
    target_link_libraries(qlock_session PRIVATE pxs::scenario pxs::app)
    add_test(NAME qlock_session COMMAND qlock_session)
    add_executable(qlock_osc_loopback test/osc_loopback.cpp)
    target_compile_features(qlock_osc_loopback PRIVATE cxx_std_20)
    target_link_libraries(qlock_osc_loopback PRIVATE pxs::scenario pxs::app)
    add_test(NAME qlock_osc_loopback COMMAND qlock_osc_loopback)
    set_tests_properties(qlock_osc_loopback PROPERTIES SKIP_RETURN_CODE 77)
endif()
