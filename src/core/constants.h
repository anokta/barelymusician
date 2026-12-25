#ifndef BARELYMUSICIAN_CORE_CONSTANTS_H_
#define BARELYMUSICIAN_CORE_CONSTANTS_H_

#include <cstdint>

namespace barely {

// Envelope epsilon error which is set to -60 decibels.
inline constexpr float kEnvelopeEpsilon = 1e-3f;

// Invalid pool index.
inline constexpr uint32_t kInvalidIndex = UINT32_MAX;

// Maximum delay feedback to keep the output stable.
inline constexpr float kMaxDelayFeedback = 0.9995f;

// Maximum number of frames to process per block.
inline constexpr int32_t kMaxBlockFrameCount = 64;

// Maximum filter frequency in hertz.
inline constexpr float kMaxFilterFreq = 24000.0f;

// Minimum filter frequency in hertz.
inline constexpr float kMinFilterFreq = 20.0f;

// Reference frequency which is tuned to middle C in hertz.
inline constexpr float kReferenceFreq = 261.62555f;

// Number of stereo channels.
inline constexpr int32_t kStereoChannelCount = 2;

}  // namespace barely

#endif  // BARELYMUSICIAN_CORE_CONSTANTS_H_
