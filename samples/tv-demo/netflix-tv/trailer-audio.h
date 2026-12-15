// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>

namespace NetflixTv
{
class TrailerAudio
{
public:
  using Clock = std::chrono::steady_clock;
  ~TrailerAudio();
  void Play(const std::string& file, Clock::time_point videoOrigin);
  void Stop();

private:
  void Run();
  void Decode(const std::string& file, Clock::time_point origin, uint64_t ticket);

  std::mutex              mutex;
  std::condition_variable wake;
  std::string             pending;
  Clock::time_point       pendingOrigin;
  uint64_t                generation{};
  bool                    quitting{};
  std::thread             worker;
};
} // namespace NetflixTv
