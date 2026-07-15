#pragma once
// Thread-safety annotations are compile-time hints only; make them no-ops.
#ifndef GUARDED_BY
#define GUARDED_BY(x)
#endif
#ifndef ABSL_GUARDED_BY
#define ABSL_GUARDED_BY(x)
#endif
#ifndef EXCLUSIVE_LOCKS_REQUIRED
#define EXCLUSIVE_LOCKS_REQUIRED(...)
#endif
#ifndef LOCKS_EXCLUDED
#define LOCKS_EXCLUDED(...)
#endif
