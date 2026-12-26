#ifndef __SDL_WINDOW_H__
#define __SDL_WINDOW_H__

#include <yars/configuration/data/Data.h>
#include <yars/view/gui/CameraMan.h>
#include <yars/view/gui/WindowConfiguration.h>
#include <yars/view/gui/SceneGraph.h>
#include <yars/view/gui/TextOverlay.h>
#include <yars/view/gui/OgreHandler.h>
#include <yars/view/gui/GuiMutex.h>

#include <OGRE/Ogre.h>
#include <SDL2/SDL.h>

#ifdef USE_CAPTURE_VIDEO
#include <yars/view/gui/VideoCapture.h>
#endif // USE_CAPTURE_VIDEO

#include <atomic>
#include <chrono>
#include <pthread.h>

namespace yars {

class SdlWindow
{
public:
    SdlWindow(int index);
    ~SdlWindow();

    void reset();
    void quit();
    void step();
    /** Moves the camera, to be called before a picture is drawn. False if the followed object has jumped since the last
     * call, as at a reset. */
    bool follow();
    void handleEvent(SDL_Event &event);
    bool visible();
    void wait();
    bool added();
    void setAdded();
    bool closed();
    void close();

    void captureVideo();
#ifdef USE_CAPTURE_VIDEO
    bool captureRunning();
    void startCaptureVideo();
    void stopCaptureVideo();
#endif // USE_CAPTURE_VIDEO
    void toggleShadows();
    void setupOSD();

private:
    void __osd();
    void __setupSDL();
    /** False if the screen does not offer so many samples per pixel. */
    bool __openWindow(int samples);
    // True if pictures or a video will be saved.
    bool __willFilm();
    // No longer visible and not drawn any more.
    void __hide();
    // Everything that depends on the size of the window or on the screen it is on.
    void __fitToWindow();
    void __fitText();
    void __showText();
    void __prepareFont(const std::string &fname);
    void __processKeyEvent(int key, int mod);
    void __printViewpoint();
    void __restoreViewpoint();
    // The time that the camera may move now, in steps of the simulation.
    double __stepsSinceLastMove();
    // Moves the camera freely, way in its own directions.
    void __fly(const Ogre::Vector3 &way, const P3D &turn);
    void __toggleFollowing();
    void __nextFollowMode();
    void __previousFollowMode();
    void __nextFollowable();
    void __previousFollowable();
    void __capture();
    void __drawAgain();
    void __captureImageFrame();
    void __handleFingerUp(SDL_Event &event);
    void __handleFingerDown(SDL_Event &event);

    // Set _camYaw / _camPitch from a desired view direction (pos -> lookAt).
    // Called when the XML's <camera> block is first applied so the FPS state
    // matches the requested initial orientation.
    void __syncCameraEulerFromLookAt(const Ogre::Vector3 &pos, const Ogre::Vector3 &lookAt);
    // Write the camera orientation from current _camYaw / _camPitch.
    // Clamps pitch to avoid the up-axis singularity.
    void __applyCameraOrientation();

#ifdef USE_CAPTURE_VIDEO
    void __toggleCaptureMovie();
    void __closeMovie();
    void __captureMovieFrame();
    void __initMovie();

    VideoCapture *_videoCapture;

    bool _captureRunning;
    std::atomic<bool> _captureWanted; // the physics thread asks, step() starts and stops
    int _captureFrameRate;
    unsigned long _captureStart;
    unsigned long _frameIndex;
#endif

    Ogre::RenderWindow *_window;
    Ogre::Camera *_camera;
    Ogre::SceneNode *_cameraNode;
    Ogre::Viewport *_viewport;
    Ogre::SceneManager *_sceneManager;

    DataObject *_followableObject;
    DataScreen *_data;
    DataCamera *_camData;
    int _followableIndex;
    P3D _followed; // where it was at the last call of follow
    WindowConfiguration *_windowConfiguration;
    CameraMan *_cameraMan;
    bool _mousePressed;
    bool _imgCaptureRunning;
    int _imgCaptureFrameIndex;
    string _framesDirectory;
    bool _firstCapture;
    unsigned long _lastCaptureStep;
    int _fps;
    unsigned int _lastTime;
    unsigned int _currentTime;
    unsigned int _lastStep;
    TextOverlay *_textOverlay;
    stringstream _fpsString;
    stringstream _sst;
    int _index;
    int _shadowMode;
    int _nextShadowMode;
    string _statsString;
    string _timeString;
    string _robotString;
    string _legendString;
    struct Text { string id; string font; int height; }; // height in points
    std::vector<Text> _texts;
    float _textScale;

    OgreHandler *_ogreHandler;

    Ogre::Vector3 _cpos;
    Ogre::Vector3 _cdir;
    Ogre::Vector3 _clookAt;
    Ogre::Vector3 _cameraVelocity;
    P3D _ypos;
    P3D _ylookAt;
    P3D _camAngularVelocity;
    // FPS-style camera state: yaw (around world up), pitch (around camera-local
    // right after yaw). Rebuilding orientation from these every frame avoids
    // accumulated roll from quaternion drift / degenerate poles. Pitch is
    // clamped to (-π/2 + ε, π/2 - ε) so we never end up looking exactly
    // straight up or down with an undefined right vector.
    Ogre::Radian _camYaw;
    Ogre::Radian _camPitch;
    // Captured at __setScene() so the "restore initial viewpoint"
    // keyboard shortcut can snap the camera back to the XML-defined
    // starting state regardless of how far the user dragged.
    Ogre::Vector3 _initialCameraPosition;
    Ogre::Vector3 _initialCameraLookAt;
    Uint32 _windowID;
    SDL_Window *_sdlWindow;
    SDL_GLContext _glContext;
    bool _moved; // the camera, at least once
    std::chrono::steady_clock::time_point _movedAtTime;
    unsigned long _movedAtStep;
    bool _visible;
    bool _added;
    bool _closed;

    static bool _simulationRunning;
    static int _nrOfWindows;
};

} // namespace yars

#endif // __SDL_WINDOW_H__
