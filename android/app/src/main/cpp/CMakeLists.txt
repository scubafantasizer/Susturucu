cmake_minimum_required(VERSION 3.22)
project(susturucu VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ── Fetch Oboe ────────────────────────────────────────────────────────────────
include(FetchContent)
FetchContent_Declare(
    oboe
    GIT_REPOSITORY https://github.com/google/oboe.git
    GIT_TAG        1.8.0
)
FetchContent_MakeAvailable(oboe)

# ── Source files ──────────────────────────────────────────────────────────────
add_library(
    susturucu
    SHARED
    oboe_engine.cpp
    latency_calibrator.cpp
    vss_lms_filter.cpp
    crest_factor_guard.cpp
    susturucu_jni.cpp
)

# ── Include paths ─────────────────────────────────────────────────────────────
target_include_directories(susturucu PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${oboe_SOURCE_DIR}/include
)

# ── Compiler optimizations ────────────────────────────────────────────────────
target_compile_options(susturucu PRIVATE
    -O3
    -ffast-math
    -funroll-loops
    -fno-exceptions   # keep binary lean; we use error codes
)

# ── Link libraries ────────────────────────────────────────────────────────────
target_link_libraries(susturucu
    oboe
    android
    log
    atomic
)
