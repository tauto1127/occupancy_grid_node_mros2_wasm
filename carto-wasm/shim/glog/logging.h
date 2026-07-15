// WASM shim for glog/logging.h
//
// submap_painter.cc / app.cpp use only the CHECK family (some with a streamed
// "<< message"). We map them onto <cassert> and swallow the streamed message
// with a no-op sink, so glog (and its gflags/unwind deps) is removed entirely.
#ifndef CARTOGRAPHER_WASM_SHIM_GLOG_LOGGING_H_
#define CARTOGRAPHER_WASM_SHIM_GLOG_LOGGING_H_

#include <cassert>

namespace cartographer_shim {
struct LogSink {
  template <typename T>
  LogSink& operator<<(const T&) {
    return *this;
  }
};
}  // namespace cartographer_shim

// `assert(cond), LogSink()` lets an optional `<< msg` bind to the sink (<<
// binds tighter than the comma operator). With NDEBUG the assert is a no-op.
#define CHECK(cond) assert(cond), ::cartographer_shim::LogSink()
#define CHECK_EQ(a, b) assert((a) == (b)), ::cartographer_shim::LogSink()
#define CHECK_NE(a, b) assert((a) != (b)), ::cartographer_shim::LogSink()
#define CHECK_LE(a, b) assert((a) <= (b)), ::cartographer_shim::LogSink()
#define CHECK_LT(a, b) assert((a) < (b)), ::cartographer_shim::LogSink()
#define CHECK_GE(a, b) assert((a) >= (b)), ::cartographer_shim::LogSink()
#define CHECK_GT(a, b) assert((a) > (b)), ::cartographer_shim::LogSink()

#endif  // CARTOGRAPHER_WASM_SHIM_GLOG_LOGGING_H_
