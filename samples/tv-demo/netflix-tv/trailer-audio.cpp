// SPDX-License-Identifier: Apache-2.0
#include "trailer-audio.h"
#include "clip-stream.h"
#include <algorithm>
#include <cstdio>
#include <utility>
#include <vector>
extern "C" {
#include <libswresample/swresample.h>
#include <pulse/error.h>
#include <pulse/simple.h>
}

namespace NetflixTv
{
namespace
{
// The audio thread owns the blocking PulseAudio client and its short queue.
// Closing a track on pause or cancel discards any unplayed samples.
constexpr int64_t queueUs = 50000;
struct Output
{
  ~Output()
  {
    if(device)
    {
      pa_simple_flush(device, nullptr);
      pa_simple_free(device);
    }
    swr_free(&converter);
  }

  bool Open(AVFrame* frame)
  {
    const pa_sample_spec format{PA_SAMPLE_S16NE, static_cast<uint32_t>(frame->sample_rate), 2};
    if(!pa_sample_spec_valid(&format)) return false;
    inputRate   = frame->sample_rate;
    inputFormat = frame->format;
    channels    = frame->ch_layout.nb_channels;
    AVChannelLayout stereo = AV_CHANNEL_LAYOUT_STEREO;
    if(swr_alloc_set_opts2(&converter, &stereo, AV_SAMPLE_FMT_S16, frame->sample_rate,
                           &frame->ch_layout, static_cast<AVSampleFormat>(frame->format),
                           frame->sample_rate, 0, nullptr) < 0 ||
       swr_init(converter) < 0) return false;

    const auto           bytes = static_cast<uint32_t>(pa_usec_to_bytes(queueUs, &format));
    const pa_buffer_attr buffer{UINT32_MAX, bytes, UINT32_MAX, UINT32_MAX, UINT32_MAX};
    int                  error{};
    device = pa_simple_new(nullptr, "Netflix TV", PA_STREAM_PLAYBACK, nullptr, "Trailer", &format, nullptr, &buffer, &error);
    if(!device) std::fprintf(stderr, "Netflix TV: no audio output (%s), continuing silently\n", pa_strerror(error));
    return device != nullptr;
  }

  bool Write(AVFrame* frame, int skip)
  {
    // Keep the input sample rate. Only the sample format and layout change.
    if(frame->sample_rate != inputRate || frame->format != inputFormat || frame->ch_layout.nb_channels != channels) return false;
    samples.resize(4u * frame->nb_samples);
    auto*     data = samples.data();
    const int n    = swr_convert(converter, &data, frame->nb_samples, const_cast<const uint8_t**>(frame->extended_data), frame->nb_samples);
    if(n < 0) return false;
    if(n <= skip) return true;
    int error{};
    if(pa_simple_write(device, data + 4 * skip, 4u * (n - skip), &error) >= 0) return true;
    std::fprintf(stderr, "Netflix TV: audio output lost (%s)\n", pa_strerror(error));
    return false;
  }

  int                  inputRate{}, inputFormat{}, channels{};
  pa_simple*           device{};
  SwrContext*          converter{};
  std::vector<uint8_t> samples;
};
} // namespace

TrailerAudio::~TrailerAudio()
{
  {
    std::lock_guard<std::mutex> lock(mutex);
    quitting = true;
    ++generation;
  }
  wake.notify_one();
  if(worker.joinable()) worker.join();
}

void TrailerAudio::Play(const std::string& file, Clock::time_point videoOrigin)
{
  std::lock_guard<std::mutex> lock(mutex);
  if(!worker.joinable()) worker = std::thread(&TrailerAudio::Run, this);
  ++generation;
  pending       = file;
  pendingOrigin = videoOrigin;
  wake.notify_one();
}

void TrailerAudio::Stop()
{
  std::lock_guard<std::mutex> lock(mutex);
  ++generation;
  pending.clear();
  wake.notify_one();
}

void TrailerAudio::Run()
{
  std::unique_lock<std::mutex> lock(mutex);
  for(;;)
  {
    wake.wait(lock, [&] { return quitting || !pending.empty(); });
    if(quitting) return;
    auto       file   = std::exchange(pending, {});
    const auto ticket = generation;
    const auto origin = pendingOrigin;
    lock.unlock();
    Decode(file, origin, ticket);
    lock.lock();
  }
}

void TrailerAudio::Decode(const std::string& file, Clock::time_point origin, uint64_t ticket)
{
  using namespace std::chrono;
  ClipStream track;
  if(!track.Open(file, AVMEDIA_TYPE_AUDIO)) return;

  // Use video time zero for both tracks, preserving any offset in the MP4.
  const auto  timeBase = track.stream->time_base;
  const int   index    = av_find_best_stream(track.input, AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
  const auto* video    = index < 0 ? nullptr : track.input->streams[index];
  const auto  zero     = video && video->start_time != AV_NOPTS_VALUE ? av_rescale_q(video->start_time, video->time_base, timeBase) : 0;
  const auto  startUs  = duration_cast<microseconds>(Clock::now() - origin).count();
  // Start slightly before a resume point so AAC can reconstruct its overlap.
  if(startUs > 100000)
  {
    const auto target = zero + av_rescale_q(startUs - 100000, {1, 1000000}, timeBase);
    av_seek_frame(track.input, track.stream->index, target, AVSEEK_FLAG_BACKWARD);
  }

  Output output;
  while(track.Next())
  {
    auto*      frame = track.frame;
    const auto pts   = frame->best_effort_timestamp;
    if(pts == AV_NOPTS_VALUE || frame->sample_rate <= 0) return;
    const auto when = origin + microseconds(av_rescale_q(pts - zero, timeBase, {1, 1000000}));
    {
      std::unique_lock<std::mutex> lock(mutex);
      if(wake.wait_until(lock, when - microseconds(queueUs), [&] { return ticket != generation; })) return;
    }
    if(!output.device && !output.Open(frame)) return;
    // Trim the preroll, including a partial frame, after opening the device.
    const auto lateUs = duration_cast<microseconds>(Clock::now() - when).count();
    const auto skip   = av_rescale(std::max<int64_t>(0, lateUs), frame->sample_rate, 1000000);
    if(skip >= frame->nb_samples) continue;
    {
      std::lock_guard<std::mutex> lock(mutex);
      if(ticket != generation) return;
    }
    if(!output.Write(frame, static_cast<int>(skip))) return;
  }
  if(output.device) pa_simple_drain(output.device, nullptr);
}
} // namespace NetflixTv
