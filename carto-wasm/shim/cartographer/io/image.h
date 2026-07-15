// WASM shim for cartographer/io/image.h
//
// The real header pulls cartographer/io/color.h -> common/math.h ->
// ceres/ceres.h, plus file_writer.h / points_batch.h that we never use.
// submap_painter.cc / app.cpp only need three things from here, so we provide
// just those (the Image class and PNG writing are dropped). Cairo itself is the
// real library, built for WASM.
#ifndef CARTOGRAPHER_IO_IMAGE_H_
#define CARTOGRAPHER_IO_IMAGE_H_

#include <memory>

#include "cairo/cairo.h"

namespace cartographer {
namespace io {

// The only cairo image format Cartographer uses.
constexpr cairo_format_t kCairoFormat = CAIRO_FORMAT_ARGB32;

// std::unique_ptr for Cairo surfaces.
using UniqueCairoSurfacePtr =
    std::unique_ptr<cairo_surface_t, void (*)(cairo_surface_t*)>;

inline UniqueCairoSurfacePtr MakeUniqueCairoSurfacePtr(
    cairo_surface_t* surface) {
  return UniqueCairoSurfacePtr(surface, cairo_surface_destroy);
}

// std::unique_ptr for Cairo contexts.
using UniqueCairoPtr = std::unique_ptr<cairo_t, void (*)(cairo_t*)>;

inline UniqueCairoPtr MakeUniqueCairoPtr(cairo_t* context) {
  return UniqueCairoPtr(context, cairo_destroy);
}

}  // namespace io
}  // namespace cartographer

#endif  // CARTOGRAPHER_IO_IMAGE_H_
