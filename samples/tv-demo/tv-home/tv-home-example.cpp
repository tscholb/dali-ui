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
    auto game = TvHome::GameConfig::environment();
    bool memoryLog = false, keepTabs = false;
    int next = 1;
    for(int i = 1; i < argc; ++i)
    {
      const std::string option = argv[i];
      if(option == "--memory-log") memoryLog = true;
      else if(option == "--keep-tabs") keepTabs = true;
      else if(option.rfind("--game-entry=", 0) == 0) game.entry = argv[i] + sizeof("--game-entry=") - 1;
      else if(option.rfind("--game-layers=", 0) == 0) game.layers = argv[i] + sizeof("--game-layers=") - 1;
      else if(option == "--game-shared") game.shared = "1";
      else if(option == "--game-blur") game.blur = "1";
      else if(option.rfind("--game-blur=", 0) == 0) game.blur = argv[i] + sizeof("--game-blur=") - 1;
      else if(option.rfind("--game-", 0) == 0) throw std::runtime_error("Unknown option " + option);
      else argv[next++] = argv[i];
    }
    argc = next;
    argv[argc] = nullptr;
    if(argc >= 2)
    {
      std::string op = argv[1];
      if(op == "--test")
      {
        TvHome::Model(library).configureGame(game);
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
        m.configureGame(game);
        for(int i = 3; i < argc; ++i) m.key(argv[i]);
        TvHome::writeScene(library, m.scene(), argv[2]);
        return 0;
      }
    }
    Application application = Application::New(&argc, &argv);
    UiConfig::New().Apply();
    TvHome::HomeController controller(library, memoryLog, keepTabs, game);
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
