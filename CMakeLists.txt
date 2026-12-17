#################
# Configuration #
#################

# CMake

cmake_minimum_required(VERSION 3.24)

# Project

set(ULIB_VERSION_MAJOR 0)
set(ULIB_VERSION_MINOR 3)
set(ULIB_VERSION_PATCH 2)
set(ULIB_VERSION "${ULIB_VERSION_MAJOR}.${ULIB_VERSION_MINOR}.${ULIB_VERSION_PATCH}")

set(ULIB_AUTHOR "Ivano Bilenchi")
set(ULIB_AUTHOR_URL "https://ivanobilenchi.com")
set(ULIB_COPYRIGHT_YEAR "2018-2026")
set(ULIB_GIT_URL "https://github.com/IvanoBilenchi/ulib")

project(
    uLib
    VERSION "${ULIB_VERSION}"
    DESCRIPTION "A modern library for C applications."
    HOMEPAGE_URL "${ULIB_GIT_URL}"
    LANGUAGES C
)

# Variables

set(ULIB_PROJECT_DIR "${CMAKE_CURRENT_LIST_DIR}")
set(ULIB_OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}")
set(ULIB_PUBLIC_HEADERS_DIR "${ULIB_PROJECT_DIR}/include")
set(ULIB_SRC_DIR "${ULIB_PROJECT_DIR}/src")
set(ULIB_PRIVATE_HEADERS_DIR "${ULIB_SRC_DIR}")
set(ULIB_DOCS_DIR "${ULIB_PROJECT_DIR}/docs")
set(ULIB_TEST_DIR "${ULIB_PROJECT_DIR}/test")
set(ULIB_BENCH_DIR "${ULIB_PROJECT_DIR}/bench")
set(ULIB_EXAMPLES_DIR "${ULIB_PROJECT_DIR}/examples")
set(ULIB_HEADERS_OUT_DIR "${ULIB_OUTPUT_DIR}/include")
set(ULIB_UTILS_DIR "${ULIB_PROJECT_DIR}/utils")

if(ZEPHYR_BASE OR CMAKE_SYSTEM_NAME STREQUAL "Generic")
    set(ULIB_CONCURRENCY_DEFAULT OFF)
else()
    set(ULIB_CONCURRENCY_DEFAULT ON)
endif()

# CMake settings

list(APPEND CMAKE_MODULE_PATH "${ULIB_UTILS_DIR}/cmake")
include(CMakeUtils)

# Cache variables

option(ULIB_DOCS "Enable the documentation targets" OFF)
option(ULIB_TESTS "Enable the test targets" ${PROJECT_IS_TOP_LEVEL})
option(ULIB_CPP_TESTS "Compile the tests as C++" OFF)
option(ULIB_BENCHMARKS "Enable the benchmark targets" ${PROJECT_IS_TOP_LEVEL})
option(ULIB_EXAMPLES "Enable the example targets" ${PROJECT_IS_TOP_LEVEL})
option(ULIB_LTO "Enable link-time optimization, if available" ON)
option(ULIB_OPTIMIZE_FOR_HOST "Enable host CPU optimizations (keep OFF for distribution)" OFF)
option(ULIB_CLANG_TIDY "Enable clang-tidy, if available" OFF)
option(ULIB_LEAKS "Enable debugging of memory leaks" OFF)
option(ULIB_CONCURRENCY "Enable concurrency support" ${ULIB_CONCURRENCY_DEFAULT})
option(ULIB_LOCK_ADAPTIVE_SPIN "Enable adaptive spinning in locks" ON)
option(ULIB_LARGE_THREAD_ID "Use 64 bit thread identifiers" OFF)
option(ULIB_NATIVE_FUTEX "Use the platform's native futex, where it has one" ON)
option(ULIB_COLOR "Enable colored output" ON)

int_option(ULIB_EXPECTED_THREADS "Threads expected to be blocked at once" DEFAULT 16 MIN 4 MAX 256)
int_option(ULIB_THREAD_STACK_SIZE "Stack size for threads uLib allocates itself" DEFAULT 2048 MIN 1)

enum_option(
    ULIB_ASSERTIONS "Enable assertions"
    VALUES AUTO ON OFF
)
enum_option(
    ULIB_LOG_LEVEL "Default log level"
    VALUES TRACE DEBUG PERF INFO WARN ERROR FATAL OFF
    DEFAULT INFO
)
enum_option(
    ULIB_LIBRARY_TYPE "Type of library to build"
    VALUES STATIC SHARED OBJECT
)
enum_option(
    ULIB_TYPES "Size of library types"
    VALUES NORMAL TINY HUGE
)

list_option(ULIB_SANITIZERS "Enabled sanitizers"
            VALUES address undefined thread)

list_option(ULIB_USER_HEADERS "User-specified header files")
list_option(ULIB_USER_SOURCES "User-specified source files")

set(ULIB_MACRO_OVERRIDES MALLOC CALLOC REALLOC FREE STACKALLOC STACKFREE)
foreach(ULIB_MACRO ${ULIB_MACRO_OVERRIDES})
    string(TOLOWER "ulib_${ULIB_MACRO}" ULIB_MACRO_LOWER)
    string_option("ULIB_OVERRIDE_${ULIB_MACRO}" "${ULIB_MACRO_LOWER} override")
endforeach()

# Target settings

set(ULIB_COMPILE_FEATURES c_std_11)

if(ZEPHYR_BASE)
    set(ULIB_LIBRARY_TYPE OBJECT)
endif()

if(NOT ULIB_ASSERTIONS STREQUAL "AUTO")
    if(ULIB_ASSERTIONS)
        list(APPEND ULIB_PRIVATE_DEFINES "ULIB_ASSERT=1")
    else()
        list(APPEND ULIB_PRIVATE_DEFINES "ULIB_ASSERT=0")
    endif()
endif()

if(ULIB_LEAKS)
    set(ULIB_OVERRIDE_MALLOC p_uleak_malloc)
    set(ULIB_OVERRIDE_CALLOC p_uleak_calloc)
    set(ULIB_OVERRIDE_REALLOC p_uleak_realloc)
    set(ULIB_OVERRIDE_FREE p_uleak_free)
    list(APPEND ULIB_PRIVATE_DEFINES ULIB_LEAKS)
    list(APPEND ULIB_USER_HEADERS "uleak.h")
endif()

foreach(ULIB_MACRO ${ULIB_MACRO_OVERRIDES})
    if(ULIB_OVERRIDE_${ULIB_MACRO})
        list(APPEND ULIB_PUBLIC_DEFINES "ULIB_${ULIB_MACRO}=${ULIB_OVERRIDE_${ULIB_MACRO}}")
    endif()
endforeach()

list(APPEND ULIB_PRIVATE_DEFINES
    ULIB_BUILDING
    ULIB_VERSION_MAJOR=${ULIB_VERSION_MAJOR}
    ULIB_VERSION_MINOR=${ULIB_VERSION_MINOR}
    ULIB_VERSION_PATCH=${ULIB_VERSION_PATCH}
)

if(MSVC)
    list(APPEND ULIB_PRIVATE_CFLAGS /W4 /wd4200 /wd4324 /wd4996)
    if(ULIB_CONCURRENCY)
        list(APPEND ULIB_PUBLIC_CFLAGS /experimental:c11atomics)
    endif()
else()
    list(APPEND ULIB_PRIVATE_CFLAGS
        -Wall
        -Wextra
        -Wpedantic
        -Wconversion
        -Wsign-conversion
        -Wdouble-promotion
        -Wformat=2
        -Wmissing-format-attribute
        -Wundef
        $<$<COMPILE_LANGUAGE:C>:-Wmissing-prototypes>
    )
endif()

if(ULIB_LTO)
    include(CheckIPOSupported)
    check_ipo_supported(RESULT CMAKE_INTERPROCEDURAL_OPTIMIZATION)
endif()

if(ULIB_TYPES STREQUAL "TINY")
    list(APPEND ULIB_PUBLIC_DEFINES ULIB_TINY)
elseif(ULIB_TYPES STREQUAL "HUGE")
    list(APPEND ULIB_PUBLIC_DEFINES ULIB_HUGE)
endif()

if(NOT ULIB_COLOR)
    list(APPEND ULIB_PUBLIC_DEFINES ULIB_NO_COLOR)
endif()

if(ULIB_LOG_LEVEL)
    list(APPEND ULIB_PUBLIC_DEFINES ULIB_LOG_LEVEL=ULOG_${ULIB_LOG_LEVEL})
else()
    list(APPEND ULIB_PUBLIC_DEFINES ULIB_NO_LOGGING)
endif()

if(ULIB_CONCURRENCY)
    list(APPEND ULIB_PUBLIC_DEFINES ULIB_CONCURRENCY_REQUESTED)

    math(EXPR ULIB_PARK_BUCKETS "${ULIB_EXPECTED_THREADS} * 4")
    math_log2(${ULIB_PARK_BUCKETS} ULIB_PARK_BUCKET_BITS)
    message(STATUS "uLib: Using ${ULIB_PARK_BUCKETS} park buckets (${ULIB_PARK_BUCKET_BITS} bits) for ${ULIB_EXPECTED_THREADS} expected threads")

    list(APPEND ULIB_PRIVATE_DEFINES
        "ULIB_PARK_BUCKET_BITS=${ULIB_PARK_BUCKET_BITS}"
        "ULIB_PARK_WAKE_BATCH=${ULIB_EXPECTED_THREADS}"
        "ULIB_THREAD_STACK_SIZE=${ULIB_THREAD_STACK_SIZE}"
    )
endif()

if(NOT ULIB_LOCK_ADAPTIVE_SPIN)
    list(APPEND ULIB_PRIVATE_DEFINES ULIB_LOCK_NO_SPIN)
endif()

if(ULIB_LARGE_THREAD_ID)
    list(APPEND ULIB_PUBLIC_DEFINES ULIB_LARGE_THREAD_ID)
endif()

if(NOT ULIB_NATIVE_FUTEX)
    list(APPEND ULIB_PRIVATE_DEFINES ULIB_NO_NATIVE_FUTEX)
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # Needed for clock_gettime, localtime_r, syscall, etc. in strict ISO builds.
    list(APPEND ULIB_PRIVATE_DEFINES _POSIX_C_SOURCE=200809L _DEFAULT_SOURCE)
endif()

if(ULIB_CLANG_TIDY)
    find_package(ClangTidy REQUIRED)
endif()

# Sources

file(GLOB ULIB_PUBLIC_HEADERS CONFIGURE_DEPENDS "${ULIB_PUBLIC_HEADERS_DIR}/*.h")
file(GLOB ULIB_PRIVATE_HEADERS CONFIGURE_DEPENDS "${ULIB_PRIVATE_HEADERS_DIR}/*.h")

file(GLOB ULIB_SOURCES CONFIGURE_DEPENDS "${ULIB_SRC_DIR}/*.c")
list(APPEND ULIB_SOURCES ${ULIB_USER_SOURCES})

###########
# Targets #
###########

add_library(ulib-internal INTERFACE)
target_compile_options(ulib-internal INTERFACE ${ULIB_PRIVATE_CFLAGS})

if(ULIB_OPTIMIZE_FOR_HOST)
    target_optimize_for_host(ulib-internal INTERFACE)
endif()

add_library(ulib ${ULIB_LIBRARY_TYPE})
target_sources(
    ulib
    PRIVATE ${ULIB_SOURCES}
    PRIVATE FILE_SET private_headers
        TYPE HEADERS
        BASE_DIRS "${ULIB_PRIVATE_HEADERS_DIR}"
        FILES ${ULIB_PRIVATE_HEADERS}
    PUBLIC FILE_SET public_headers
        TYPE HEADERS
        BASE_DIRS "${ULIB_PUBLIC_HEADERS_DIR}"
        FILES ${ULIB_PUBLIC_HEADERS}
)
set_target_properties(
    ulib PROPERTIES
    PREFIX ""
    C_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON
)
target_compile_features(ulib PUBLIC ${ULIB_COMPILE_FEATURES})
target_compile_options(ulib PUBLIC ${ULIB_PUBLIC_CFLAGS})
target_compile_definitions(ulib PUBLIC ${ULIB_PUBLIC_DEFINES} PRIVATE ${ULIB_PRIVATE_DEFINES})
target_force_include(ulib PUBLIC ${ULIB_USER_HEADERS})
target_add_sanitizers(ulib PUBLIC ${ULIB_SANITIZERS})
target_link_libraries(ulib PRIVATE ulib-internal)

if(ZEPHYR_BASE)
    target_link_libraries(ulib PRIVATE zephyr_interface zephyr_generated_headers)
    # Suppress warnings from Zephyr headers.
    target_include_directories(
        ulib SYSTEM PRIVATE
        $<TARGET_PROPERTY:zephyr_interface,INTERFACE_INCLUDE_DIRECTORIES>
    )
endif()

if(ULIB_CONCURRENCY)
    find_package(Threads)
    if(TARGET Threads::Threads)
        target_link_libraries(ulib PRIVATE Threads::Threads)
    endif()
endif()

if(WIN32)
    target_link_libraries(ulib PRIVATE psapi)
    if (ULIB_CONCURRENCY)
        target_link_libraries(ulib PRIVATE Synchronization)
    endif()
endif()

if(ULIB_LIBRARY_TYPE STREQUAL "SHARED")
    target_compile_definitions(ulib PUBLIC ULIB_SHARED)
endif()

if(ULIB_CLANG_TIDY)
    clang_tidy_check(ulib)
endif()

install(TARGETS ulib FILE_SET public_headers)

# Subprojects

if(ULIB_DOCS)
    add_subdirectory("${ULIB_DOCS_DIR}")
endif()

if(ULIB_TESTS)
    enable_testing()
    add_subdirectory("${ULIB_TEST_DIR}")
endif()

if(ULIB_BENCHMARKS)
    enable_testing()
    add_subdirectory("${ULIB_BENCH_DIR}")
endif()

if(ULIB_EXAMPLES)
    add_subdirectory("${ULIB_EXAMPLES_DIR}")
endif()
