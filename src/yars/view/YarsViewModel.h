#ifndef __YARS_VIEW_MODEL_H__
#define __YARS_VIEW_MODEL_H__

#include <yars/view/console/ConsoleView.h>
#include <yars/view/gui/OgreHandler.h>
#include <yars/view/gui/SdlWindow.h>

#include <SDL2/SDL.h>
#include <atomic>
#include <memory>

namespace yars {

class YarsViewModel
{
  public:
    YarsViewModel();
    ~YarsViewModel() = default;

    void initialiseView();
    void reset();
    void visualiseScene();

    void quit();
    void run();
    /** After run(): the window was closed, but the simulation still waits for a client. */
    bool simulationWaits() const { return _simulationWaits; }
    void synched();
    void toggleShadows();
    void toggleCaptureVideo();
    void createNewWindow();

  private:
    void __initialiseFollowable();
    void __newWindow();
    void __createWindow();
    void __toggleCaptureVideo();

    std::vector<std::unique_ptr<SdlWindow>> _windowManager;
    std::vector<std::unique_ptr<SdlWindow>> _newWindows;
    int                     _drawFequency;
    int                     _visualiseCalled;
    // Set by the simulation and read by the window, or the other way round.
    std::atomic<bool>       _run;
    std::atomic<bool>       _sync;
    std::atomic<bool>       _syncedStep;
    std::atomic<bool>       _toggleAsked;
    bool                    _toggleVideo;
    bool                    _simulationWaits;
    OgreHandler            *_ogreHandler;
    SDL_Event               _event;
    unsigned long           _timeStamp;
    int                     _first;
    int                     _last;
};

} // namespace yars

#endif // __YARS_VIEW_MODEL_H__
