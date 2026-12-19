# occupancy_grid_node (WASM integration)
#
# Sources: the mros2 app + the trimmed Cartographer submap_painter + the
# BOOST_NO_EXCEPTIONS hook. The Cartographer/Cairo dependency wall is closed by
# the thin shims under carto-wasm/shim (see ADR-003 / E2E card).
#
# The same sources also build as a native Linux executable when the top-level
# project is configured without the wasi-sdk toolchain (MROS2_TARGET_WASI is
# FALSE). Only the Cairo, Boost.Iostreams and zlib inputs differ then.
set(_OGN ${PROJECT_SOURCE_DIR}/workspace/${MROS2_APPNAME})

set(apl_SRCS
	${_OGN}/app.cpp
	${_OGN}/carto-wasm/src/submap_painter.cc
	${_OGN}/carto-wasm/src/boost_throw.cc
)

# Cartographer/Cairo/Boost(noexcept) require building without exceptions/RTTI
# (matches the mros2 embedded sysroot / ADR-004). The native build keeps the
# same flags so both builds run the same code paths.
set(apl_CXXFLAGS -fno-exceptions -fno-rtti)

if(MROS2_TARGET_WASI)
  # Extra include dirs consumed by compile_to_wasm() if defined.
  # Order matters: the shim tree must win over the real cartographer headers
  # (only common/port.h is meant to resolve to the real one).
  set(apl_INCLUDES
	${_OGN}/carto-wasm/shim            # cartographer/glog/absl shims
	${CARTOGRAPHER_ROOT}               # real headers (only common/port.h reached)
	/usr/include/eigen3                # Eigen (header-only)
	${CARTOGRAPHER_LIBRARY_ROOT}/wasi/boost-headers # reproducible Boost headers
	${CARTOGRAPHER_LIBRARY_ROOT}/wasi/zlib    # zlib.h
	${_OGN}/carto-wasm/cairo-inc       # "cairo/cairo.h" spelling
  )

  set(apl_SYSTEM_INCLUDES
	${_OGN}/carto-wasm/shim-setjmp     # setjmp no-op (off-path scan-converters)
  )

  set(apl_LIBS
	${PROJECT_SOURCE_DIR}/third_party/lib/libcairo.a
	${PROJECT_SOURCE_DIR}/third_party/lib/libpixman-1.a
	${CARTOGRAPHER_LIBRARY_ROOT}/wasi/boost/libboost_iostreams-noexcept.a
	${ZLIB_LIBRARY}
  )

  list(APPEND apl_CXXFLAGS
	-D_WASI_EMULATED_MMAN -D_WASI_EMULATED_SIGNAL -D_WASI_EMULATED_PROCESS_CLOCKS
  )
  set(apl_LINK_LIBS
	-lwasi-emulated-mman -lwasi-emulated-signal
  )
else()
  # Native: Cairo and pixman built natively as static libraries from the same
  # versions as the WASI ones (build_native_deps.bash), Boost.Iostreams
  # gzip/zlib built natively from the same
  # Boost 1.74 headers with -fno-exceptions, and zlib built natively from the
  # same source as the WASI libz.a. The real setjmp is available, so the
  # setjmp shim is not used.
  set(NATIVE_CAIRO_INCLUDE_DIR "" CACHE PATH
      "Directory containing cairo/cairo.h for the native build")
  set(NATIVE_CAIRO_LIBRARY "" CACHE FILEPATH
      "Cairo static library for the native build")
  set(NATIVE_PIXMAN_LIBRARY "" CACHE FILEPATH
      "pixman static library that the native Cairo links")
  set(NATIVE_BOOST_INCLUDE_DIR "" CACHE PATH
      "Boost 1.74 headers with the GCC/libstdc++/Linux config added")
  set(NATIVE_BOOST_IOSTREAMS_LIBRARY "" CACHE FILEPATH
      "Boost.Iostreams (gzip, zlib) built natively with -fno-exceptions")
  foreach(_var NATIVE_CAIRO_INCLUDE_DIR NATIVE_CAIRO_LIBRARY NATIVE_PIXMAN_LIBRARY
               NATIVE_BOOST_INCLUDE_DIR NATIVE_BOOST_IOSTREAMS_LIBRARY
               ZLIB_LIBRARY)
    if(NOT EXISTS "${${_var}}")
      message(FATAL_ERROR "${_var} must point to an existing path for the native build: '${${_var}}'")
    endif()
  endforeach()

  set(apl_INCLUDES
	${_OGN}/carto-wasm/shim
	${CARTOGRAPHER_ROOT}
	/usr/include/eigen3
	${NATIVE_BOOST_INCLUDE_DIR}
	${CARTOGRAPHER_LIBRARY_ROOT}/wasi/zlib
	${NATIVE_CAIRO_INCLUDE_DIR}
  )

  set(apl_LIBS
	${NATIVE_CAIRO_LIBRARY}
	${NATIVE_PIXMAN_LIBRARY}
	${NATIVE_BOOST_IOSTREAMS_LIBRARY}
	${ZLIB_LIBRARY}
  )
endif()

# Optimization for the app sources only (app.cpp, submap_painter.cc,
# boost_throw.cc). Set per source file: mros2 is an INTERFACE library, so the
# mROS 2 and embeddedRTPS sources are compiled in the same target and must keep
# the top-level "-g -O0". Source-file options come after it on the command
# line, so e.g. -O2 here wins. Empty keeps the old build.
set(OGN_APP_OPT "" CACHE STRING "Optimization flags for the app sources, e.g. -O2")
if(OGN_APP_OPT)
  set_source_files_properties(${apl_SRCS} PROPERTIES COMPILE_OPTIONS "${OGN_APP_OPT}")
endif()

# mROS 2 logs at INFO and above (2026-12-19): MROS2_DEBUG printed several
# lines per message and per service reply ("[MROS2LIB] message get ...",
# "sequenceNumber_pub ..."), about 60 us each on chiwawa. The mros2 sources
# are compiled in this directory (INTERFACE library), so the definition
# reaches them; mros2/include/mros2/logging.h reads it.
add_compile_definitions(MROS2_LOG_MIN_SEVERITY=1)
