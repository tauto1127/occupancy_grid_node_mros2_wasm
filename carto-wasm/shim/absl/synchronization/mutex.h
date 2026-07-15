#pragma once
// Minimal absl::Mutex / absl::MutexLock shim backed by std::mutex.
// app.cpp only needs default construction, and RAII locking via MutexLock.
#include <mutex>

#include "absl/base/thread_annotations.h"

namespace absl {

class Mutex {
 public:
  Mutex() = default;
  Mutex(const Mutex&) = delete;
  Mutex& operator=(const Mutex&) = delete;

  void Lock() { m_.lock(); }
  void Unlock() { m_.unlock(); }
  bool TryLock() { return m_.try_lock(); }

  std::mutex& std_mutex() { return m_; }

 private:
  std::mutex m_;
};

class MutexLock {
 public:
  explicit MutexLock(Mutex* mu) : mu_(mu) { mu_->Lock(); }
  MutexLock(const MutexLock&) = delete;
  MutexLock& operator=(const MutexLock&) = delete;
  ~MutexLock() { mu_->Unlock(); }

 private:
  Mutex* const mu_;
};

}  // namespace absl
