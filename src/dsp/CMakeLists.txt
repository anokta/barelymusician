barelymusician_target_sources(
  bit_crusher.h
  chorus.h
  compressor.h
  delay_filter.h
  distortion.h
  envelope.h
  tone_filter.h
  one_pole_filter.h
  osc_wavetable.h
  reverb.h
  sample_generators.h
  sidechain.h
)

if(ENABLE_TESTS)
  target_sources(
    barelymusician_test PRIVATE
    bit_crusher_test.cpp
    chorus_test.cpp
    distortion_test.cpp
    one_pole_filter_test.cpp
    osc_wavetable_test.cpp
    sample_generators_test.cpp
  )
endif()
