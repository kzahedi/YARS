#include "main/YarsMainControl.h"

#include "view/console/ConsoleView.h"

#include <iostream>
#include <thread>
#include <memory>

#ifdef USE_VISUALISATION
// #ifdef SUPPRESS_ALL_OUTPUT
#define PRINT_START_UP_MESSAGE(a) ;
// #else
// #  define PRINT_START_UP_MESSAGE(a) cout << a << endl;
// #endif

#include "main/MainLoopThread.h"
#include "view/YarsViewControl.h"
#include "view/YarsViewModel.h"
#include <yars/configuration/data/Data.h>

int mainFunction(int argc, char **argv)
{
  auto ymc = std::make_unique<YarsMainControl>(argc, argv);

  if (__YARS_GET_USE_VISUALISATION)
  {
    ConsoleView *cv = ConsoleView::instance();
    auto yvc = std::make_unique<YarsViewControl>();
    auto yvm = std::make_unique<YarsViewModel>();
    yvc->setModel(yvm.get());

    // Wire physics step notification to GUI sync (replaces observer pattern)
    ymc->setStepCallback([&yvc]() { yvc->onNextStep(); });
    // Wire physics quit notification to GUI (signals GUI run() loop to exit)
    ymc->setQuitCallback([&yvc]() { yvc->onQuit(); });
#ifdef USE_CAPTURE_VIDEO
    // Wire auto-toggle video capture when recording starts/stops
    ymc->setToggleCaptureCallback([&yvc]() { yvc->onToggleCaptureVideo(); });
#endif

    std::thread pThread(
        &YarsMainControl::run, // pointer to member function to execute in thread
        ymc.get());

    yvm->run();

    if (yvm->simulationWaits())
    {
      cerr << "The window was closed while a controller waited for its client. YARS ends without it." << endl;
      exit(0); // as after Ctrl-C
    }

    pThread.join();

    // Now that the physics thread has finished and the GUI thread
    // (this thread) has returned from YarsViewModel::run(), it is safe
    // to destroy the global Data singleton without risking concurrent
    // access from SDL / OGRE callbacks.
    Data::close();
  }
  else
  {
    // YarsMainControl *ymc = new YarsMainControl(argc, argv);
    ymc->run();
  }

  // return app.exec();
  cout << "Good bye." << endl;
  return 0;
}

#else // NO VISUALISATION
int mainFunction(int argc, char **argv)
{
  YarsMainControl *ymc = new YarsMainControl(argc, argv);
  ymc->run();
  return 0;
}
#endif

int main(int argc, char **argv)
{
  return mainFunction(argc, argv);
}
