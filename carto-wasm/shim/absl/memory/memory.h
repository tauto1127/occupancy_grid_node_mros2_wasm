#pragma once
// Minimal absl::make_unique shim -> std::make_unique (C++17).
// app.cpp only includes this absl header, yet also uses absl::Mutex/MutexLock
// and the bare GUARDED_BY annotation (which come transitively in real absl).
// Pull them in here so the single include suffices.
#include <memory>

#include "absl/base/thread_annotations.h"
#include "absl/synchronization/mutex.h"

namespace absl {
using std::make_unique;
}  // namespace absl
