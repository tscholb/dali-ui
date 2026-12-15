// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <atomic>
#include <pulse/simple.h>

// Only the mock executable replaces the audio device. The MP4 decoder,
// resampler and player controls still run on their normal threads.
namespace AudioProbe
{
inline std::atomic<unsigned> opened{}, closed{}, writes{};
inline std::atomic<bool>     stereo{};
} // namespace AudioProbe

struct pa_simple
{
};

extern "C" pa_simple* pa_simple_new(const char*, const char*, pa_stream_direction_t direction, const char*, const char*,
                                    const pa_sample_spec* format, const pa_channel_map*, const pa_buffer_attr*, int*)
{
  AudioProbe::stereo = direction == PA_STREAM_PLAYBACK && format->format == PA_SAMPLE_S16NE && format->channels == 2;
  ++AudioProbe::opened;
  return new pa_simple;
}

extern "C" int pa_simple_write(pa_simple*, const void*, size_t bytes, int*)
{
  if(bytes && bytes % 4 == 0) ++AudioProbe::writes;
  return 0;
}

extern "C" int pa_simple_flush(pa_simple*, int*)
{
  return 0;
}

extern "C" int pa_simple_drain(pa_simple*, int*)
{
  return 0;
}

extern "C" void pa_simple_free(pa_simple* device)
{
  delete device;
  ++AudioProbe::closed;
}
