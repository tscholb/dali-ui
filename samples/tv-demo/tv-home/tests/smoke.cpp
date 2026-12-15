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

namespace Test
{
void EmitGlobalTimerSignal();
}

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
    int  step    = 0;
    auto emitKey = [&](const std::string& key, bool down)
    {
      auto window = harness.GetWindow();
      auto event  = Dali::KeyEvent::New();
      event.SetKeyName(key.c_str());
      event.SetState(down ? Dali::KeyEvent::DOWN : Dali::KeyEvent::UP);
      window.KeyEventSignal().Emit(window, event);
    };
    auto send = [&](const std::string& key)
    {emitKey(key,true);emitKey(key,false); };
    auto run = [&](std::string key)
    {
      send(key);
      auto          limit  = std::chrono::steady_clock::now() + std::chrono::seconds(20);
      int           stable = 0;
      TvHome::Stats t;
      do
      {
        harness.SendNotification();
        harness.Render(16);
        harness.RunIdles();
        Test::AsyncTaskManager::ProcessAllCompletedTasks();
        t      = controller.Probe();
        stable = t.pending || controller.IsTransitioning() ? 0 : stable + 1;
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
      } while(stable < 4 && std::chrono::steady_clock::now() < limit);
      log << step++ << ',' << key << ',' << t.ready << ',' << t.total << ',' << t.textures << ',' << t.pixelMiB << std::endl;
      if(!t.total || t.pending || controller.IsTransitioning()) throw std::runtime_error("Unready images at key " + key);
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
      if(e.key == "app0Base")
      {
        auto plate = Dali::Ui::View::DownCast(v);
        if(!plate || plate.GetCornerSquareness().x <= 0.f || std::abs(plate.GetCornerSquareness().x - e.squareness) > .001f)
          throw std::runtime_error("App squircle did not reach DALi");
      }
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
    run("g");
    auto      warm  = run("p");
    auto      rails = TvHome::Model(lib).rails();
    const int extra = rails.size() > 1 ? std::min<size_t>(TvHome::Model::CardsVisible, rails[1].size()) : 0;
    if(warm.total != raster.total + extra) throw std::runtime_error("Unexpected preload range");
    auto prefetched = root.GetChildAt(offset);
    run("Down");
    run("Down");
    if(extra && (!prefetched.GetParent() || std::abs(prefetched.GetCurrentProperty<Dali::Vector3>(Dali::Actor::Property::POSITION).y - 545.f) > .5f))
      throw std::runtime_error("Prefetched view was not reused on the next shelf");
    prefetched.Reset();
    for(auto key : {"Down", "Up", "Home", "p", "m", "Down", "Right", "Return", "Return", "Escape", "m", "Home"}) run(key);
    send("Up");
    send("Right");
    if(lib.covers[0] != lib.covers[1] && !controller.IsTransitioning()) throw std::runtime_error("Missing outgoing banner");
    for(auto key : {"Right", "Left", "Right", "Up", "Right", "Right", "Right", "Left"}) send(key);
    const auto home = run("Home");
    if(root.GetChildCount() != offset + expected.size() || home.total != raster.total || std::abs(home.pixelMiB - raster.pixelMiB) > .01)
      throw std::runtime_error("Rapid navigation retained a banner");
    for(auto key : TvHome::tour()) run(key);
    auto hasLabel = [&](const char* value)
    {
      for(uint32_t i = 0; i < root.GetChildCount(); ++i)
      {
        auto label = Dali::Ui::Label::DownCast(root.GetChildAt(i));
        if(label && label.GetText() == value) return true;
      }
      return false;
    };
    for(auto key : {"Up", "Up", "Left"}) run(key);
    if(!hasLabel("전체 설정") || hasLabel("자막")) throw std::runtime_error("Incorrect settings preview");
    run("Left");
    if(hasLabel("전체 설정")) throw std::runtime_error("Stale settings preview");
    for(auto key : {"Right", "Down", "Down", "Down"}) run(key);
    if(!hasLabel("자막") || !hasLabel("고객지원")) throw std::runtime_error("Missing expanded settings");
    for(auto key : {"Up", "Up", "Right", "Right", "Return", "Down"}) run(key);
    if(!hasLabel("AI 최적화") || !hasLabel("AI 축구 모드 프로")) throw std::runtime_error("Missing AI picture modes");
    for(auto key : {"Up", "Return", "Left", "Left", "Return", "Up", "Return"}) run(key);
    if(!hasLabel("‹    설정 검색")) throw std::runtime_error("Missing settings search");
    for(auto key : {"Escape", "Down", "Down", "Right", "Return", "Down"}) run(key);
    if(!hasLabel("AI 최적화") || !hasLabel("음성 강조") || !hasLabel("소리 출력")) throw std::runtime_error("Missing sound modes");
    for(auto key : {"Up", "Escape", "Escape", "Escape", "Down", "Right", "Return", "Left"}) run(key);
    if(!hasLabel("75")) throw std::runtime_error("Brightness adjustment failed");
    // Restore the initial brightness before comparing home actor counts.
    for(auto key : {"Right", "Return", "Escape", "Left", "Return", "Right"}) run(key);
    emitKey("Return", true);
    Test::EmitGlobalTimerSignal();
    emitKey("Return", false);
    run("Down");
    if(!hasLabel("이름과 아이콘 편집")) throw std::runtime_error("Missing hold menu");
    for(auto key : {"Escape", "Return", "Escape", "Escape", "Left", "Return", "b", "q", "Delete", "F2", "Return"}) run(key);
    if(!hasLabel("보관함에 추가")) throw std::runtime_error("Search could not open detail");
    // The HDMI card replaces the original film and its two progress bars.
    TvHome::Model inputHome(lib);
    inputHome.lastInput   = 1;
    const auto inputCount = inputHome.scene().size();
    run("Home");
    if(!hasLabel("HDMI 1") || root.GetChildCount() != offset + inputCount) throw std::runtime_error("Incorrect HDMI resume card");
    run("Return");
    if(!hasLabel("셋톱박스")) throw std::runtime_error("Could not resume HDMI 1");
    run("Escape");
    for(int i = 1; i < 6; ++i)
    {
      run("Home");
      run("Up");
      run("Up");
      for(int j = 0; j < i; ++j) run("Right");
      run("Return");
      if(i == 2 || i == 3) run("Down");
      run("Return");
      const char* labels[] = {"", "아트 모드로 감상", "채널 편성표", "게임 환경", "레시피 저장", "NOVA    /    앱 상세 정보"};
      if(!hasLabel(labels[i])) throw std::runtime_error("Missing tab action " + std::to_string(i));
      run("Right");
      run("Return");
      run("Escape");
      run("Home");
      if(root.GetChildCount() != offset + inputCount || !hasLabel("HDMI 1")) throw std::runtime_error("Incorrect home after leaving tab " + std::to_string(i));
    }
    for(auto key : {"Home", "Up", "Up", "Right", "Right", "Right", "Right", "Right", "Right", "Return"}) run(key);
    if(!hasLabel("내 보관함")) throw std::runtime_error("Missing saved panel");
    run("Home");
    run("Right");
    run("Return");
    auto before = run("b");
    auto guide  = run("F1");
    if(!hasLabel("TV 홈 가이드") || guide.total != before.total || guide.textures != before.textures || guide.pixelMiB != before.pixelMiB)
      throw std::runtime_error("F1 guide missing or changed image memory");
    run("b");
    for(int i = 0; i < 4; ++i) Test::EmitGlobalTimerSignal();
    run("Escape");
    if(hasLabel("TV 홈 가이드") || !hasLabel("Esc    닫기")) throw std::runtime_error("Guide did not preserve detail");
    for(int i = 0; i < 4; ++i) Test::EmitGlobalTimerSignal();
    if(hasLabel("Esc    닫기")) throw std::runtime_error("Tour did not resume from its paused step");
    run("b");
    std::cout << "PASS: " << step << " settled scenes, mock home " << raster.pixelMiB << " -> " << gradient.pixelMiB << " MiB\n";
    return 0;
  }
  catch(const std::exception& e)
  {
    std::cerr << e.what() << std::endl;
    return 1;
  }
}
