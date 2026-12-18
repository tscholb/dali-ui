// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <cerrno>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <map>
#include <sstream>
#include <string>
#include <vector>
#ifdef __linux__
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#endif
#ifdef TV_DEMO_NVML
#include <dlfcn.h>
#endif

namespace TvDemo::Gpu
{
// These are separate views of memory. Never total across clients, regions or
// APIs: a shared allocation can be reported more than once.
using Counters = std::map<std::string, uint64_t>;

// Only fixed reason codes are logged. No file contents or other clients' PIDs.
enum class Result
{
  Missing,
  Denied,
  ReadError,
  NoDrmInfo,
  NoCounters,
  Unsupported,
  NoPid,
  Reported
};

inline const char* Name(Result result)
{
  switch(result)
  {
    case Result::Missing:
      return "missing";
    case Result::Denied:
      return "denied";
    case Result::NoDrmInfo:
      return "no_drm_info";
    case Result::NoCounters:
      return "no_counters";
    case Result::Unsupported:
      return "unsupported_format";
    case Result::NoPid:
      return "pid_absent";
    case Result::Reported:
      return "reported";
    default:
      return "read_error";
  }
}

inline Result Failure(int error)
{
  if(error == EACCES || error == EPERM) return Result::Denied;
  if(error == ENOENT || error == ENOTDIR) return Result::Missing;
  return Result::ReadError;
}

inline Result ReadDrm(std::istream& input, const std::string& fd, Counters& counters)
{
  std::string driver, device{"platform"}, client, line;
  Counters    metrics;
  bool        drm = false, memoryKey = false;
  while(std::getline(input, line))
  {
    if(line.compare(0, 4, "drm-") != 0) continue;
    drm = true;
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
      memoryKey = true;
      uint64_t    bytes{};
      std::string unit;
      fields >> std::ws;
      if(fields.peek() == '-' || !(fields >> bytes)) continue;
      if(fields >> unit)
      {
        const uint64_t scale = unit == "KiB" ? 1024u : unit == "MiB" ? 1048576u
                                                     : unit == "B"   ? 1u
                                                                     : 0u;
        if(!scale || bytes > UINT64_MAX / scale || fields >> unit) continue;
        bytes *= scale;
      }
      metrics[key] = bytes;
    }
  }
  if(input.bad()) return Result::ReadError;
  if(!drm) return Result::NoDrmInfo;
  if(driver.empty()) return Result::Unsupported;
  if(metrics.empty()) return memoryKey ? Result::Unsupported : Result::NoCounters;
  // Duplicate file descriptors share one client. Without a client id keep
  // the fd visible rather than treating the result as a per-process total.
  const auto source = "drm/" + driver + "/" + device + "/" + (client.empty() ? "fd-" + fd : "client-" + client);
  for(const auto& metric : metrics) counters[source + "/" + metric.first] = metric.second;
  return Result::Reported;
}

inline Result ReadMali(std::istream& input, unsigned pid, uint64_t pageSize, Counters& counters)
{
  // Only the kbase layout with an explicit pid and used_pages is supported.
  std::string device, line;
  const auto  processId = std::to_string(pid);
  bool        table = false, recognized = false, invalid = false;
  Counters    metrics;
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
    else if(!device.empty() && a == "kctx" && b == "pid" && c == "used_pages")
      recognized = table = true;
    else if(table && !device.empty() && b == processId)
    {
      uint64_t           pages{};
      std::istringstream value(c);
      if((value >> pages) && value.eof() && c.front() != '-' && pageSize &&
         pages <= (UINT64_MAX - metrics["mali/" + device + "/context-used"]) / pageSize)
        metrics["mali/" + device + "/context-used"] += pageSize * pages;
      else
        invalid = true;
    }
  }
  if(input.bad()) return Result::ReadError;
  if(!recognized || invalid) return Result::Unsupported;
  if(metrics.empty()) return Result::NoPid;
  counters.insert(metrics.begin(), metrics.end());
  return Result::Reported;
}

#ifdef TV_DEMO_NVML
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

  Result Read(unsigned pid, Counters& counters) const
  {
    unsigned devices{};
    if(!ready || count(&devices)) return Result::ReadError;
    const auto before  = counters.size();
    bool       queried = false;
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
      queried = true;
      for(unsigned j = 0; j < size; ++j)
      {
        const auto& entry = processes[j];
        if(entry.pid == pid && entry.usedGpuMemory != ~0ULL)
          counters["nvml/" + std::to_string(i) + "/graphics-used"] = entry.usedGpuMemory;
      }
    }
    if(counters.size() != before) return Result::Reported;
    return queried ? Result::NoPid : Result::ReadError;
  }
};
#endif

struct Report
{
  Counters    counters;
  std::string details;
  const char* Status() const
  {
    return !counters.empty() ? "reported" : "unavailable";
  }

  template<class Write>
  void Print(const std::string& key, Write write) const
  {
    if(!details.empty()) write(key + details);
    for(const auto& metric : counters)
    {
      std::ostringstream counter;
      counter << key << " counter=" << metric.first << " bytes=" << metric.second
              << " MiB=" << std::fixed << std::setprecision(3) << (metric.second / 1048576.0);
      write(counter.str());
    }
  }
};

#ifdef __linux__
inline Result ReadDeviceFiles(Counters& counters)
{
  DIR* directory = opendir("/proc/self/fdinfo");
  if(!directory) return Failure(errno);
  Result result = Result::NoDrmInfo;
  while(auto* entry = readdir(directory))
  {
    if(entry->d_name[0] == '.') continue;
    const std::string fd(entry->d_name);
    struct stat       info{};
    Result            current;
    if(stat(("/proc/self/fd/" + fd).c_str(), &info) != 0)
    {
      if(errno == ENOENT) continue; // descriptors can close during traversal
      current = Failure(errno);
    }
    else
    {
      if(!S_ISCHR(info.st_mode)) continue;
      std::ifstream input("/proc/self/fdinfo/" + fd);
      current = input ? ReadDrm(input, fd, counters) : Failure(errno);
    }
    // Unrelated character devices must not mask the GPU driver's reason.
    if(current == Result::NoDrmInfo || result == Result::Reported) continue;
    if(current == Result::Reported || result == Result::NoDrmInfo || current == Result::Denied ||
       (result != Result::Denied && (current == Result::Unsupported || current == Result::NoCounters)))
      result = current;
  }
  closedir(directory);
  return result;
}
#endif

inline Report Sample()
{
  Report report;
#ifdef __linux__
  const auto pid      = static_cast<unsigned>(getpid());
  const long pageSize = sysconf(_SC_PAGESIZE);
  for(const char* name : {"mali0", "mali"})
  {
    std::ifstream input(std::string("/sys/kernel/debug/") + name + "/gpu_memory");
    const auto    result = !input ? Failure(errno) : pageSize <= 0 ? Result::ReadError
                                                                   : ReadMali(input, pid, pageSize, report.counters);
    report.details += std::string(" ") + name + "=" + Name(result);
    if(result == Result::Reported) break;
  }
  report.details += std::string(" drm=") + Name(ReadDeviceFiles(report.counters));
#ifdef TV_DEMO_NVML
  if(access("/dev/nvidiactl", R_OK) == 0)
  {
    static Nvidia nvidia;
    report.details += std::string(" nvml=") + Name(nvidia.Read(pid, report.counters));
  }
  else
    report.details += std::string(" nvml=") + Name(Failure(errno));
#endif
#else
  report.details = " gpu_probe=unsupported_platform";
#endif
  return report;
}
} // namespace TvDemo::Gpu
