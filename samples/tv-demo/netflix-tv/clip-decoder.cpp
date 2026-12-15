// SPDX-License-Identifier: Apache-2.0
#include "clip-decoder.h"
#include "clip-stream.h"
#include <algorithm>
#include <utility>
extern "C" {
#include <libswscale/swscale.h>
}

namespace NetflixTv
{
ClipDecoder::~ClipDecoder()
{
  {
    std::lock_guard<std::mutex> lock(mutex);
    quitting = true;
    ++generation;
  }
  wake.notify_one();
  if(worker.joinable()) worker.join();
}

void ClipDecoder::Start(const std::string& file, Mode mode, int startMs)
{
  if(file.empty()) return Cancel();
  std::lock_guard<std::mutex> lock(mutex);
  if(!worker.joinable()) worker = std::thread(&ClipDecoder::Run, this);
  ++generation;
  pending      = file;
  pendingMode  = mode;
  pendingStart = mode == Mode::TRAILER ? std::max(0, startMs) : 0;
  dropBefore   = 0;
  paused       = false;
  ready        = {};
  finished     = false;
  wake.notify_one();
}

void ClipDecoder::Pause(bool value)
{
  std::lock_guard<std::mutex> lock(mutex);
  paused = value;
  if(!paused) wake.notify_one();
}

void ClipDecoder::Cancel()
{
  std::lock_guard<std::mutex> lock(mutex);
  ++generation;
  pending.clear();
  ready    = {};
  finished = true;
  wake.notify_one();
}

ClipDecoder::Frame ClipDecoder::Take(int elapsedMs, int dropBeforeMs)
{
  std::lock_guard<std::mutex> lock(mutex);
  dropBefore = std::max(dropBefore, dropBeforeMs);
  if(!ready.pixels || ready.ms > elapsedMs) return {};
  wake.notify_one();
  return std::move(ready);
}

bool ClipDecoder::Finished()
{
  std::lock_guard<std::mutex> lock(mutex);
  return finished && !ready.pixels;
}

void ClipDecoder::Run()
{
  std::unique_lock<std::mutex> lock(mutex);
  for(;;)
  {
    wake.wait(lock, [&]
    { return quitting || !pending.empty(); });
    if(quitting) return;
    auto       file    = std::exchange(pending, {});
    const auto ticket  = generation;
    const auto mode    = pendingMode;
    const auto startMs = pendingStart;
    lock.unlock();
    Decode(file, ticket, mode, startMs);
    lock.lock();
    if(ticket == generation) finished = true;
  }
}

namespace
{
struct Movie : ClipStream
{
  ~Movie()
  {
    sws_freeContext(scaler);
  }
  SwsContext* scaler{};
};
} // namespace

void ClipDecoder::Decode(const std::string& file, uint64_t ticket, Mode mode, int startMs)
{
  Movie movie;
  if(!movie.Open(file, AVMEDIA_TYPE_VIDEO)) return;
  auto*         stream   = movie.stream;
  const bool    preview  = mode == Mode::PREVIEW;
  const int64_t duration = stream->duration > 0 ? av_rescale_q(stream->duration, stream->time_base, {1, 1000})
                                                : std::max<int64_t>(0, movie.input->duration / (AV_TIME_BASE / 1000));
  int64_t       first    = AV_NOPTS_VALUE;
  if(startMs > 0 && startMs < duration)
  {
    // Seek to the preceding keyframe and discard the preroll before scaling.
    // Keep timestamps on the original timeline so a second resume is accurate.
    const int64_t origin = stream->start_time == AV_NOPTS_VALUE ? 0 : stream->start_time;
    const int64_t target = origin + av_rescale_q(startMs, {1, 1000}, stream->time_base);
    if(av_seek_frame(movie.input, stream->index, target, AVSEEK_FLAG_BACKWARD) >= 0) first = origin;
  }
  else
  {
    startMs = 0;
  }
  int last = -40;
  for(;;)
  {
    {
      std::unique_lock<std::mutex> lock(mutex);
      wake.wait(lock, [&]
      { return ticket != generation || !paused; });
      if(ticket != generation) return;
    }
    if(!movie.Next()) return;
    AVFrame* f = movie.frame;
    if(f->width <= 0 || f->height <= 0) return;
    const int64_t pts = f->best_effort_timestamp;
    if(first == AV_NOPTS_VALUE) first = pts;
    const auto ms = pts == AV_NOPTS_VALUE ? last + 40 : av_rescale_q(pts - first, stream->time_base, {1, 1000});
    if(preview && ms >= 8000) return;
    if(ms < startMs || ms < last + 16) continue;
    last = static_cast<int>(ms);
    {
      std::unique_lock<std::mutex> lock(mutex);
      wake.wait(lock, [&]
      { return ticket != generation || !ready.pixels; });
      if(ticket != generation) return;
      // After a slow render, skip obsolete frames before RGBA conversion.
      if(ms < dropBefore) continue;
    }
    const float ratio = std::min({1.f, (preview ? 960.f : 1920.f) / f->width, (preview ? 540.f : 1080.f) / f->height});
    const int   w     = std::max(1, int(f->width * ratio));
    const int   h     = std::max(1, int(f->height * ratio));
    movie.scaler      = sws_getCachedContext(movie.scaler, f->width, f->height, static_cast<AVPixelFormat>(f->format),
                                             w, h, AV_PIX_FMT_RGBA, SWS_BILINEAR, nullptr, nullptr, nullptr);
    if(!movie.scaler) return;
    Frame    converted{std::make_unique<uint8_t[]>(4 * w * h + AV_INPUT_BUFFER_PADDING_SIZE), unsigned(w), unsigned(h), last, duration};
    uint8_t* dst[]    = {converted.pixels.get(), nullptr, nullptr, nullptr};
    int      stride[] = {4 * w, 0, 0, 0};
    if(sws_scale(movie.scaler, f->data, f->linesize, 0, f->height, dst, stride) != h) return;
    std::lock_guard<std::mutex> lock(mutex);
    if(ticket != generation) return;
    if(ms >= dropBefore) ready = std::move(converted);
  }
}
} // namespace NetflixTv
