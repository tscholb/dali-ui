// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <cstdint>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>
#ifdef __linux__
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#endif
#ifdef NETFLIX_TV_NVML
#include <dlfcn.h>
#endif

namespace NetflixTv::Gpu
{
// These are separate views of memory. Never total across clients, regions or
// APIs: a shared allocation can be reported more than once.
using Counters = std::map<std::string, uint64_t>;

inline void ReadDrm(std::istream& input, const std::string& fd, Counters& counters)
{
  std::string driver, device{"platform"}, client, line;
  Counters    metrics;
  while(std::getline(input, line))
  {
    if(line.compare(0, 4, "drm-") != 0) continue;
    std::istringstream fields(line);
    std::string        key;
    if(!(fields >> key) || key.back() != ':') continue;
    key.pop_back();
    if(key == "drm-driver")
      fields >> driver;
    else if(key == "drm-pdev")
      fields >> device;
    else if(key == "drm-client-id")
      fields >> client;
    else if(key.rfind("drm-resident-", 0) == 0 || key.rfind("drm-shared-", 0) == 0 ||
            key.rfind("drm-memory-", 0) == 0 ||
            (key.rfind("drm-total-", 0) == 0 && key.rfind("drm-total-cycles-", 0) != 0))
    {
      uint64_t    bytes{};
      std::string unit;
      if(!(fields >> bytes)) continue;
      if(fields >> unit)
      {
        if(unit == "KiB")
          bytes *= 1024u;
        else if(unit == "MiB")
          bytes *= 1024u * 1024u;
        else if(unit != "B")
          continue;
      }
      metrics[key] = bytes;
    }
  }
  if(driver.empty() || metrics.empty()) return;
  // Duplicate file descriptors share one client. Without a client id keep
  // the fd visible rather than treating the result as a per-process total.
  const auto source = "drm/" + driver + "/" + device + "/" + (client.empty() ? "fd-" + fd : "client-" + client);
  for(const auto& metric : metrics) counters[source + "/" + metric.first] = metric.second;
}

inline void ReadMali(std::istream& input, unsigned pid, uint64_t pageSize, Counters& counters)
{
  // Only the kbase layout with an explicit pid and used_pages is supported.
  std::string device, line;
  const auto  processId = std::to_string(pid);
  bool        table     = false;
  while(std::getline(input, line))
  {
    std::istringstream fields(line);
    std::string        a, b, c;
    if(!(fields >> a >> b >> c)) continue;
    if(b == "total" && c == "used_pages")
    {
      device = a;
      table  = false;
    }
    else if(a == "kctx" && b == "pid" && c == "used_pages")
      table = true;
    else if(table && !device.empty() && b == processId)
    {
      uint64_t           pages{};
      std::istringstream value(c);
      if((value >> pages) && value.eof()) counters["mali/" + device + "/context-used"] += pageSize * pages;
    }
  }
}

#ifdef NETFLIX_TV_NVML
// Optional desktop runtime API. Bind only the named NVML versions, so neither
// the CUDA SDK nor an NVIDIA driver is required to build or launch the demo.
class Nvidia
{
  struct Device;
  struct ProcessInfo
  {
    unsigned           pid;
    unsigned long long usedGpuMemory;
    unsigned           gpuInstanceId;
    unsigned           computeInstanceId;
  };
  static_assert(sizeof(ProcessInfo) == 24, "NVML v3 process info requires the 64-bit ABI");
  void* lib{dlopen("libnvidia-ml.so.1", RTLD_LAZY | RTLD_LOCAL)};
  template<class T>
  T Symbol(const char* name)
  {
    return lib ? reinterpret_cast<T>(dlsym(lib, name)) : nullptr;
  }

  int (*init)()                     = Symbol<int (*)()>("nvmlInit_v2");
  int (*shutdown)()                 = Symbol<int (*)()>("nvmlShutdown");
  int (*count)(unsigned*)           = Symbol<int (*)(unsigned*)>("nvmlDeviceGetCount_v2");
  int (*handle)(unsigned, Device**) = Symbol<int (*)(unsigned, Device**)>("nvmlDeviceGetHandleByIndex_v2");
  int (*graphics)(Device*, unsigned*, ProcessInfo*) =
    Symbol<int (*)(Device*, unsigned*, ProcessInfo*)>("nvmlDeviceGetGraphicsRunningProcesses_v3");
  bool ready{init && shutdown && count && handle && graphics && init() == 0};

public:
  Nvidia()                         = default;
  Nvidia(const Nvidia&)            = delete;
  Nvidia& operator=(const Nvidia&) = delete;
  ~Nvidia()
  {
    if(ready) shutdown();
    if(lib) dlclose(lib);
  }

  void Read(unsigned pid, Counters& counters) const
  {
    unsigned devices{};
    if(!ready || count(&devices)) return;
    for(unsigned i = 0; i < devices; ++i)
    {
      Device* device{};
      if(handle(i, &device)) continue;
      std::vector<ProcessInfo> processes(32);
      unsigned                 size   = processes.size();
      int                      result = graphics(device, &size, processes.data());
      if(result == 7 && size > processes.size()) // NVML_ERROR_INSUFFICIENT_SIZE
      {
        processes.resize(size);
        result = graphics(device, &size, processes.data());
      }
      if(result || size > processes.size()) continue;
      for(unsigned j = 0; j < size; ++j)
      {
        const auto& entry = processes[j];
        if(entry.pid == pid && entry.usedGpuMemory != ~0ULL)
          counters["nvml/" + std::to_string(i) + "/graphics-used"] = entry.usedGpuMemory;
      }
    }
  }
};
#endif

inline Counters Sample()
{
  Counters counters;
#ifdef __linux__
  const auto pid      = static_cast<unsigned>(getpid());
  const long pageSize = sysconf(_SC_PAGESIZE);
  if(pageSize > 0)
  {
    for(const char* file : {"/sys/kernel/debug/mali0/gpu_memory", "/sys/kernel/debug/mali/gpu_memory"})
    {
      std::ifstream input(file);
      if(!input) continue;
      ReadMali(input, pid, pageSize, counters);
      if(!counters.empty()) break;
    }
  }
  if(DIR* directory = opendir("/proc/self/fdinfo"))
  {
    while(auto* entry = readdir(directory))
    {
      if(entry->d_name[0] == '.') continue;
      const std::string fd(entry->d_name);
      struct stat       info{};
      if(stat(("/proc/self/fd/" + fd).c_str(), &info) != 0 || !S_ISCHR(info.st_mode)) continue;
      std::ifstream input("/proc/self/fdinfo/" + fd);
      if(input) ReadDrm(input, fd, counters);
    }
    closedir(directory);
  }
#ifdef NETFLIX_TV_NVML
  if(access("/dev/nvidiactl", R_OK) == 0)
  {
    static Nvidia nvidia;
    nvidia.Read(pid, counters);
  }
#endif
#endif
  return counters;
}
} // namespace NetflixTv::Gpu
