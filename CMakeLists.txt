cmake_minimum_required(VERSION 3.21)
project(QuirewiseColor VERSION 0.1.0 LANGUAGES C)

# Quirewise Color: dependency-free C11 ICC/Lab and blend math. No dependency
# on Core, Types, PDF, SDK, IR, any codec, or third-party library.

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
include(CTest)

option(QUIREWISE_COLOR_BUILD_SHARED "Build quirewise_color as a shared library" OFF)
option(QUIREWISE_COLOR_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
option(QUIREWISE_COLOR_BUILD_EXAMPLES "Build example programs" OFF)

if(QUIREWISE_COLOR_BUILD_SHARED)
    set(QWC_LIBRARY_TYPE SHARED)
else()
    set(QWC_LIBRARY_TYPE STATIC)
endif()

add_library(quirewise_color ${QWC_LIBRARY_TYPE}
    src/color_math.c src/color_icc.c src/color_status.c)
add_library(Quirewise::Color ALIAS quirewise_color)
set_target_properties(quirewise_color PROPERTIES
    EXPORT_NAME Color
    OUTPUT_NAME quirewise_color
    POSITION_INDEPENDENT_CODE ON
    C_STANDARD 11
    C_STANDARD_REQUIRED ON
    C_EXTENSIONS OFF)
target_compile_features(quirewise_color PUBLIC c_std_11)
target_include_directories(quirewise_color
    PUBLIC
        "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
        "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>")

if(QUIREWISE_COLOR_BUILD_SHARED)
    target_compile_definitions(quirewise_color
        PRIVATE QUIREWISE_COLOR_EXPORTS
        PUBLIC QUIREWISE_COLOR_SHARED)
    if(NOT WIN32)
        set_target_properties(quirewise_color PROPERTIES
            C_VISIBILITY_PRESET hidden
            VISIBILITY_INLINES_HIDDEN ON)
    endif()
endif()
if(NOT WIN32 AND NOT MSVC)
    target_link_libraries(quirewise_color INTERFACE m)
endif()

function(qwc_apply_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4)
        if(QUIREWISE_COLOR_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE /WX)
        endif()
    else()
        target_compile_options(${target} PRIVATE
            -Wall -Wextra -Wpedantic -Wshadow
            -Wstrict-prototypes -Wmissing-prototypes)
        if(QUIREWISE_COLOR_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE -Werror)
        endif()
    endif()
endfunction()

qwc_apply_warnings(quirewise_color)

install(TARGETS quirewise_color EXPORT QuirewiseColorTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(FILES include/quirewise/color/color.h
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/quirewise/color)
install(EXPORT QuirewiseColorTargets
    NAMESPACE Quirewise::
    FILE QuirewiseColorTargets.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/QuirewiseColor)

configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/QuirewiseColorConfig.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/QuirewiseColorConfig.cmake"
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/QuirewiseColor)
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/QuirewiseColorConfigVersion.cmake"
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion)
install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/QuirewiseColorConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/QuirewiseColorConfigVersion.cmake"
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/QuirewiseColor)

install(FILES README.md CHANGELOG.md VERSION LICENSE
    DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/doc/quirewise-color)
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/docs")
    install(DIRECTORY docs/ DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/doc/quirewise-color)
endif()

if(BUILD_TESTING)
    function(qwc_test name source)
        add_executable(${name} ${source})
        target_compile_features(${name} PRIVATE c_std_11)
        target_link_libraries(${name} PRIVATE Quirewise::Color)
        qwc_apply_warnings(${name})
        add_test(NAME ${name} COMMAND ${name})
    endfunction()

    qwc_test(quirewise_color_test tests/color_test.c)
    qwc_test(quirewise_color_status_test tests/color_status_test.c)

    include(CheckLanguage)
    check_language(CXX)
    if(CMAKE_CXX_COMPILER)
        enable_language(CXX)
        add_executable(quirewise_color_cpp_test tests/cpp_test.cpp)
        target_compile_features(quirewise_color_cpp_test PRIVATE cxx_std_11)
        target_link_libraries(quirewise_color_cpp_test PRIVATE Quirewise::Color)
        add_test(NAME quirewise_color_cpp_test COMMAND quirewise_color_cpp_test)

        if(CMAKE_BUILD_TYPE)
            set(QWC_CTEST_BUILD_TYPE "${CMAKE_BUILD_TYPE}")
        else()
            set(QWC_CTEST_BUILD_TYPE "Debug")
        endif()
        add_test(NAME quirewise_color_install_consumer
            COMMAND ${CMAKE_COMMAND}
                "-DQUIREWISE_COLOR_SOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
                "-DQUIREWISE_COLOR_BINARY_DIR=${CMAKE_CURRENT_BINARY_DIR}"
                "-DQUIREWISE_COLOR_BUILD_TYPE=${QWC_CTEST_BUILD_TYPE}"
                "-DQUIREWISE_COLOR_GENERATOR=${CMAKE_GENERATOR}"
                "-DQUIREWISE_COLOR_C_COMPILER=${CMAKE_C_COMPILER}"
                "-DQUIREWISE_COLOR_CXX_COMPILER=${CMAKE_CXX_COMPILER}"
                "-DQUIREWISE_COLOR_EXPECT_SHARED=${QUIREWISE_COLOR_BUILD_SHARED}"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/install_consumer.cmake")
        set_tests_properties(quirewise_color_install_consumer PROPERTIES RUN_SERIAL TRUE)
    endif()
endif()

if(QUIREWISE_COLOR_BUILD_EXAMPLES)
    add_executable(quirewise_color_quickstart examples/quickstart.c)
    target_compile_features(quirewise_color_quickstart PRIVATE c_std_11)
    target_link_libraries(quirewise_color_quickstart PRIVATE Quirewise::Color)
    qwc_apply_warnings(quirewise_color_quickstart)
endif()
