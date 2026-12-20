#ifndef BARELYMUSICIAN_CORE_DENORMAL_GUARD_H_
#define BARELYMUSICIAN_CORE_DENORMAL_GUARD_H_

#include <cstdint>

#if !defined(__EMSCRIPTEN__) && \
    (defined(__SSE__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 1))
#define BARELY_DENORMAL_GUARD_SSE
#include <xmmintrin.h>
#elif defined(__aarch64__) && (defined(__GNUC__) || defined(__clang__))
#define BARELY_DENORMAL_GUARD_AARCH64
#endif

namespace barely {

// Scoped FTZ guard that flushes denormal numbers to zero to avoid their processing overhead.
class DenormalGuard {
 public:
  DenormalGuard() noexcept {
#if defined(BARELY_DENORMAL_GUARD_SSE)
    state_ = _mm_getcsr();
    _mm_setcsr(state_ | kFlushToZeroBits);
#elif defined(BARELY_DENORMAL_GUARD_AARCH64)
    __asm__ __volatile__("mrs %0, fpcr" : "=r"(state_));
    __asm__ __volatile__("msr fpcr, %0" : : "r"(state_ | kFlushToZeroBits));
#endif
  }

  ~DenormalGuard() noexcept {
#if defined(BARELY_DENORMAL_GUARD_SSE)
    _mm_setcsr(state_);
#elif defined(BARELY_DENORMAL_GUARD_AARCH64)
    __asm__ __volatile__("msr fpcr, %0" : : "r"(state_));
#endif
  }

  // Non-copyable and non-movable.
  DenormalGuard(const DenormalGuard& other) noexcept = delete;
  DenormalGuard& operator=(const DenormalGuard& other) noexcept = delete;
  DenormalGuard(DenormalGuard&& other) noexcept = delete;
  DenormalGuard& operator=(DenormalGuard&& other) noexcept = delete;

 private:
#if defined(BARELY_DENORMAL_GUARD_SSE)
  // Flush-to-zero and denormals-are-zero bits.
  static constexpr unsigned int kFlushToZeroBits = 0x8040;
  unsigned int state_ = 0;
#elif defined(BARELY_DENORMAL_GUARD_AARCH64)
  // Flush-to-zero bit.
  static constexpr uint64_t kFlushToZeroBits = uint64_t{1} << 24;
  uint64_t state_ = 0;
#endif
};

}  // namespace barely

#undef BARELY_DENORMAL_GUARD_SSE
#undef BARELY_DENORMAL_GUARD_AARCH64

#endif  // BARELYMUSICIAN_CORE_DENORMAL_GUARD_H_
