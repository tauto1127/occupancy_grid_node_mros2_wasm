# occupancy_grid_node (WASM integration)
#
# Sources: the mros2 app + the trimmed Cartographer submap_painter + the
# BOOST_NO_EXCEPTIONS hook. The Cartographer/Cairo dependency wall is closed by
# the thin shims under carto-wasm/shim (see ADR-003 / E2E card).
set(_OGN ${PROJECT_SOURCE_DIR}/workspace/${MROS2_APPNAME})

set(apl_SRCS
	${_OGN}/app.cpp
	${_OGN}/carto-wasm/src/submap_painter.cc
	${_OGN}/carto-wasm/src/boost_throw.cc
)

# Extra include dirs consumed by compile_to_wasm() if defined.
# Order matters: the shim tree must win over the real cartographer headers
# (only common/port.h is meant to resolve to the real one).
set(apl_INCLUDES
	${_OGN}/carto-wasm/shim            # cartographer/glog/absl shims
	$ENV{HOME}/cartographer            # real headers (only common/port.h reached)
	/usr/include/eigen3                # Eigen (header-only)
	$ENV{HOME}/cartographer-library/wasi/boost   # boost aggregated headers
	$ENV{HOME}/cartographer-library/wasi/zlib    # zlib.h
	${_OGN}/carto-wasm/cairo-inc       # "cairo/cairo.h" spelling
	$ENV{HOME}/cairo/src
	$ENV{HOME}/cairo/_wasi/src         # generated cairo-features.h
)

set(apl_SYSTEM_INCLUDES
	${_OGN}/carto-wasm/shim-setjmp     # setjmp no-op (off-path scan-converters)
)

set(apl_LIBS
	$ENV{HOME}/cairo/_wasi/src/libcairo.a
	$ENV{HOME}/pixman/_wasi/pixman/libpixman-1.a
	$ENV{HOME}/cartographer-library/wasi/boost/libboost_iostreams-noexcept.a
	$ENV{HOME}/cartographer-library/wasi/zlib/libz.a
)

# Cartographer/Cairo/Boost(noexcept) require building without exceptions/RTTI
# (matches the mros2 embedded sysroot / ADR-004).
set(apl_CXXFLAGS
	-fno-exceptions -fno-rtti
	-D_WASI_EMULATED_MMAN -D_WASI_EMULATED_SIGNAL -D_WASI_EMULATED_PROCESS_CLOCKS
)
set(apl_LINK_LIBS
	-lwasi-emulated-mman -lwasi-emulated-signal
)
