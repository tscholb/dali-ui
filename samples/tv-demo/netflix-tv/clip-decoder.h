// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <condition_variable>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

namespace NetflixTv
{
// The worker owns all codec state. Only the UI thread creates DALi handles.
// One outstanding converted frame bounds memory even when rendering stalls.
class ClipDecoder
{
public:
  enum class Mode
  {
    PREVIEW,
    TRAILER
  };
  struct Frame
  {
    std::unique_ptr<uint8_t[]> pixels;
    unsigned                   width{}, height{};
    int                        ms{};
    int64_t                    durationMs{};
  };

  ~ClipDecoder();
  void  Start(const std::string& file, Mode mode = Mode::PREVIEW, int startMs = 0);
  void  Pause(bool value);
  void  Cancel();
  Frame Take(int elapsedMs, int dropBeforeMs = 0);
  bool  Finished();

private:
  void                    Run();
  void                    Decode(const std::string& file, uint64_t ticket, Mode mode, int startMs);
  std::mutex              mutex;
  std::condition_variable wake;
  std::string             pending;
  int                     pendingStart{}, dropBefore{};
  Mode                    pendingMode{Mode::PREVIEW};
  uint64_t                generation{};
  bool                    quitting{}, paused{}, finished{true};
  Frame                   ready;
  std::thread             worker;
};
} // namespace NetflixTv
