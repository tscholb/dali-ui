// SPDX-License-Identifier: Apache-2.0
#include <dali-ui/ui-test-application.h>
#include <ui-async-task-manager.h>
#include <ui-environment-variable.h>
#include <chrono>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <thread>
#include "home-controller.h"

int main(int argc, char** argv)
{
  try
  {
    std::ofstream log(argc > 1 ? argv[1] : "tv-home-mock.csv");
    if(!log) throw std::runtime_error("CSV open failed");
    log << "step,key,ready,views,texture_handles,pixel_mib\n"
        << std::fixed << std::setprecision(6);
    // UiTestApplication has its own environment map and ignores the process environment.
    Dali::EnvironmentVariable::SetTestEnvironmentVariable("DALI_LOAD_IMAGE_YUV_PLANES", "1");
    Dali::EnvironmentVariable::SetTestEnvironmentVariable("DALI_ENABLE_DECODE_JPEG_TO_YUV_420", "1");
    Dali::EnvironmentVariable::SetTestEnvironmentVariable("DALI_ENABLE_DECODE_JPEG_TO_YUV_444", "0");
    Dali::UiTestApplication harness(1920, 1080);
    const char*             rootPath = std::getenv("TV_HOME_RES");
    TvHome::Library         lib(rootPath ? rootPath : RESOURCES_DIR);
    TvHome::HomeController  controller(lib);
    controller.Mount(harness.GetWindow());
    int  step = 0;
    auto run  = [&](std::string key)
    {
      controller.Dispatch(key);
      auto          limit  = std::chrono::steady_clock::now() + std::chrono::seconds(20);
      int           stable = 0;
      TvHome::Stats t;
      do
      {
        harness.SendNotification();
        harness.Render();
        harness.RunIdles();
        Test::AsyncTaskManager::ProcessAllCompletedTasks();
        t      = controller.Probe();
        stable = t.pending ? 0 : stable + 1;
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
      } while(stable < 4 && std::chrono::steady_clock::now() < limit);
      log << step++ << ',' << key << ',' << t.ready << ',' << t.total << ',' << t.textures << ',' << t.pixelMiB << std::endl;
      if(!t.total || t.pending) throw std::runtime_error("Unready images at key " + key);
      return t;
    };
    auto raster = run("Home");
    // The test window may own extra root children before the sample's views.
    const auto expected = TvHome::Model(lib).scene();
    auto       root     = harness.GetWindow().GetRootLayer();
    if(root.GetChildCount() < expected.size()) throw std::runtime_error("Missing actors");
    auto offset = root.GetChildCount() - expected.size();
    for(size_t i = 0; i < expected.size(); i++)
    {
      auto        v    = root.GetChildAt(offset + i);
      auto        pos  = v.GetCurrentProperty<Dali::Vector3>(Dali::Actor::Property::POSITION);
      auto        size = v.GetCurrentProperty<Dali::Vector3>(Dali::Actor::Property::SIZE);
      const auto& e    = expected[i];
      if(std::abs(pos.x - e.x) > .5 || std::abs(pos.y - e.y) > .5 || std::abs(size.width - e.w) > .5 || std::abs(size.height - e.h) > .5)
        throw std::runtime_error("Layout mismatch for " + e.key);
    }
    auto gradient = run("g");
    auto scaled   = run("d");
    run("d");
    auto restored = run("g");
    if(gradient.total != raster.total || gradient.pixelMiB >= raster.pixelMiB || scaled.pixelMiB > gradient.pixelMiB || std::abs(raster.pixelMiB - restored.pixelMiB) > .01)
      throw std::runtime_error("Unexpected A/B result");
    auto all     = run("c");
    auto lean    = run("g");
    auto visible = run("c");
    if(all.textures <= all.total || all.total != raster.total + static_cast<int>(lib.slots.size()) || lean.pixelMiB >= all.pixelMiB || std::abs(visible.pixelMiB - gradient.pixelMiB) > .01)
      throw std::runtime_error("Unexpected stress or release result");
    for(auto key : {"g", "m", "Down", "Right", "Return", "Return", "Escape", "m", "Down", "Home", "Left", "Down", "Return"}) run(key);
    for(auto key : TvHome::tour()) run(key);
    std::cout << "PASS: " << step << " settled scenes, mock home " << raster.pixelMiB << " -> " << gradient.pixelMiB << " MiB\n";
    return 0;
  }
  catch(const std::exception& e)
  {
    std::cerr << e.what() << std::endl;
    return 1;
  }
}
