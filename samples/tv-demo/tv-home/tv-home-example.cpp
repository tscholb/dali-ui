// SPDX-License-Identifier: Apache-2.0
#include "home-controller.h"
using namespace Dali;
using namespace Dali::Ui;
int DALI_EXPORT_API main(int argc, char** argv)
{
  try
  {
    const char*     path = std::getenv("TV_HOME_RES");
    TvHome::Library library(path ? path : RESOURCES_DIR);
    if(argc >= 2)
    {
      std::string op = argv[1];
      if(op == "--test")
      {
        TvHome::exercise(library);
        return 0;
      }
      if(op == "--audit")
      {
        TvHome::audit(library, argc > 2 ? argv[2] : "tv-home-decode.csv");
        return 0;
      }
      if(op == "--scene" && argc >= 3)
      {
        TvHome::Model m(library);
        m.configureGame(std::getenv("TV_HOME_GAME_ENTRY"));
        for(int i = 3; i < argc; ++i) m.key(argv[i]);
        TvHome::writeScene(library, m.scene(), argv[2]);
        return 0;
      }
    }
    bool memoryLog = false, keepTabs = false;
    const char* gameMode = nullptr;
    int  next = 1;
    for(int i = 1; i < argc; ++i)
    {
      const std::string option = argv[i];
      if(option == "--memory-log") memoryLog = true;
      else if(option == "--keep-tabs") keepTabs = true;
      else if(option.rfind("--game-entry=", 0) == 0) gameMode = argv[i] + sizeof("--game-entry=") - 1;
      else argv[next++] = argv[i];
    }
    argc = next;
    argv[argc] = nullptr;
    Application application = Application::New(&argc, &argv);
    UiConfig::New().Apply();
    TvHome::HomeController controller(library, memoryLog, keepTabs, gameMode);
    application.InitSignal().Connect(&controller, &TvHome::HomeController::Init);
    application.MainLoop();
    return controller.MeasurementOk() ? 0 : 1;
  }
  catch(const std::exception& e)
  {
    std::cerr << "tv-home: " << e.what() << '\n';
    return 1;
  }
}
