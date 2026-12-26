#include "SdlWindow.h"

#include <algorithm>
#include <filesystem>
#include <unistd.h>

#include <yars/configuration/data/Data.h>
#include <yars/configuration/YarsConfiguration.h>
#include <yars/view/gui/KeyHandler.h>
#include <yars/view/console/ConsoleView.h>
#include <yars/util/macros.h>
#include <yars/util/OSD.h>

#include <OGRE/Ogre.h>
#include <OGRE/Overlay/OgreFont.h>
#include <OGRE/Overlay/OgreFontManager.h>
#include <OGRE/RTShaderSystem/OgreShaderGenerator.h>

#ifndef __APPLE__
namespace _SDL_
{
#endif // __APPLE__
#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>
#include <SDL2/SDL_syswm.h>
#include <SDL2/SDL_thread.h>
#ifndef __APPLE__
};

using namespace _SDL_;
#endif // __APPLE__

#include <math.h>
#include <string>


#define FACTOR 0.01

#define __NO_KEY 0
#define __CONTROL 1
#define __ALT 2
#define __SHIFT 4

#define __SHADOWTYPE_STENCIL_ADDITIVE 0
#define __SHADOWTYPE_STENCIL_MODULATIVE 1
#define __SHADOWTYPE_TEXTURE_ADDITIVE 2
#define __SHADOWTYPE_TEXTURE_ADDITIVE_INTEGRATED 3
#define __SHADOWTYPE_TEXTURE_MODULATIVE 4
#define __SHADOWTYPE_TEXTURE_MODULATIVE_INTEGRATED 5
#define __SHADOWTYPE_NONE 6

#define CHECK_IF_THERE_ARE_FOLLOWABLES                                      \
  if (Data::instance()->current()->screens()->followables() == NULL)        \
    return;                                                                 \
  if (Data::instance()->current()->screens()->followables()->o_size() == 0) \
    return;

#define GET_FOLLOWABLE(a) \
  Data::instance()->current()->screens()->followables()->followable(a)

// bad SDL, bad.. seems to be Windows only at least
#ifdef main
#undef main
#endif

// #include <boost/thread.hpp>

#include <string>

#ifdef __APPLE__
#include "OSX_wrap.h"
#endif

using namespace std;

SdlWindow::SdlWindow(int index)
    : _visible(false),
      _added(false)
{
  _index = index;
  _windowConfiguration = new WindowConfiguration(index);
  _cameraMan = new CameraMan(_windowConfiguration);
  _data = Data::instance()->current()->screens()->screen(index);
  _camData = Data::instance()->current()->screens()->screen(index)->camera();
  _mousePressed = false;
  _shiftPressed = false;
  _ctrlPressed = false;
  _altPressed = false;
  _metaPressed = false;
  _textOverlay = NULL;
  _followableObject = NULL;
  _moved = false;
  _movedAtStep = 0;
  _textScale = 0;
  // Auto-enable image capture if frames directory is specified
  string framesDir = __YARS_GET_FRAMES_DIRECTORY;
  _imgCaptureRunning = (framesDir.length() > 0);
  _imgCaptureFrameIndex = 0;
  if (_imgCaptureRunning)
    std::filesystem::create_directories(framesDir);
  _followableIndex = 0;
  _closed = false;
  _fps = 0;
  _lastTime = 0;
  _currentTime = 0;
  _lastStep = 0;
  _shadowMode = __SHADOWTYPE_TEXTURE_ADDITIVE;
  _nextShadowMode = __SHADOWTYPE_TEXTURE_ADDITIVE + 1;
  _cameraVelocity = Ogre::Vector3::ZERO;
  _camAngularVelocity = 0.0;
  __setupSDL();
  // __setScene();

  if (_windowConfiguration->useFollow) // start with following
  {
    _windowConfiguration->useFollow = false; // is set to true in __toggleFollowing
    __toggleFollowing();
  }

#ifdef USE_CAPTURE_VIDEO
  _captureRunning = false;
  _videoCapture = NULL;
#endif // USE_CAPTURE_VIDEO
}

void SdlWindow::wait()
{
  SDL_Event event;
  while (SDL_PollEvent(&event) && _visible == false)
  {
    if (event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_SHOWN)
    {
      _visible = true;
    }
    usleep(100);
    if (_visible == true)
      return;
  }
}

double SdlWindow::__stepsSinceLastMove()
{
  const auto now = std::chrono::steady_clock::now();
  const unsigned long step = __YARS_GET_CONTINUOUS_STEP;
  const double seconds = std::chrono::duration<double>(now - _movedAtTime).count();
#ifdef USE_CAPTURE_VIDEO
  const bool filming = _captureRunning || _imgCaptureRunning;
#else  // USE_CAPTURE_VIDEO
  const bool filming = _imgCaptureRunning;
#endif // USE_CAPTURE_VIDEO

  double steps = 1.0;
  // A film shows the time of the simulation, however long a picture takes.
  if (_moved && filming && !__YARS_GET_USE_PAUSE)
    steps = (double)(step - _movedAtStep);
  // The window shows the time of the one who looks at it. After a break the
  // camera does not jump.
  else if (_moved)
    steps = std::min(seconds, 0.25) * (double)__YARS_GET_SIMULATOR_FREQUENCY;

  _moved = true;
  _movedAtTime = now;
  _movedAtStep = step;
  return steps;
}

bool SdlWindow::follow()
{
  if (_closed)
    return true;

  // The camera glides on after the mouse, and loses a tenth of its speed in a
  // sixtieth of a second. _cameraVelocity is its way in such a time.
  const double steps = __stepsSinceLastMove();
  const double left = pow(0.9, steps * 60.0 / (double)__YARS_GET_SIMULATOR_FREQUENCY);
  const double times = (1.0 - left) / (1.0 - 0.9);
  const Ogre::Vector3 glide = (_cameraVelocity.length() > 0.01) ? _cameraVelocity * times : Ogre::Vector3::ZERO;
  const P3D turn = _camAngularVelocity * times;
  const bool moves = glide != Ogre::Vector3::ZERO || _camAngularVelocity.length() > 0.0001;
  _cameraVelocity *= left;
  _camAngularVelocity *= left;

  if (!_windowConfiguration->useFollow || _followableObject == NULL)
  {
    if (moves)
      __fly(glide, turn);
    return true;
  }

  _cpos = _cameraNode->getPosition();
  _cdir = _camera->getRealDirection();
  _clookAt = _cpos;
  for (int i = 0; i < 3; i++)
    _clookAt[i] += _cdir[i];
  OGRE_TO_YARS(_cpos, _ypos);
  OGRE_TO_YARS(_clookAt, _ylookAt);
  _camData->setPosition(_ypos);
  _camData->setLookAt(_ylookAt);
  P3D yarsGlide;
  OGRE_TO_YARS(glide, yarsGlide);

  _cameraMan->update(yarsGlide, steps);

  YARS_TO_OGRE(_camData->position(), _cpos);
  YARS_TO_OGRE(_camData->lookAt(), _clookAt);
  _cameraNode->setPosition(_cpos[0], _cpos[1], _cpos[2]);
  // Use the FPS-camera path here too. Plain Ogre::SceneNode::lookAt
  // with the default world-up Y is undefined when the target sits
  // directly below the camera — which is exactly the braitenberg.xml
  // top-down case once follow mode picks up the robot. The result is
  // an arbitrary roll (the upside-down view the user reported).
  // __syncCameraEulerFromLookAt + __applyCameraOrientation clamps
  // pitch a hair off the singularity so the orientation is always
  // well-defined.
  __syncCameraEulerFromLookAt(Ogre::Vector3(_cpos[0], _cpos[1], _cpos[2]),
                              Ogre::Vector3(_clookAt[0], _clookAt[1], _clookAt[2]));
  __applyCameraOrientation();

  P3D now = _followableObject->pose().position;
  P3D way = now - _followed;
  _followed = now;
  return !(way.length() > 0.5);
}

void SdlWindow::__fly(const Ogre::Vector3 &way, const P3D &turn)
{
  // FPS-style camera: track yaw and pitch as scalars and rebuild the
  // orientation each frame. This guarantees the horizon stays horizontal
  // (no roll accumulation) and handles the top-down singularity cleanly
  // by clamping pitch. See __applyCameraOrientation() for the build.
  _camYaw  -= Ogre::Radian(turn.x * FACTOR);
  _camPitch -= Ogre::Radian(turn.y * FACTOR);
  __applyCameraOrientation();

  _cameraNode->translate(way, Ogre::Node::TS_LOCAL);

  _cpos = _cameraNode->getPosition();
  _cdir = _camera->getRealDirection();
  _clookAt = _cpos;
  for (int i = 0; i < 3; i++)
    _clookAt[i] += _cdir[i];
  OGRE_TO_YARS(_cpos, _ypos);
  OGRE_TO_YARS(_clookAt, _ylookAt);
  _camData->setPosition(_ypos);
  _camData->setLookAt(_ylookAt);
}

void SdlWindow::step()
{
  if (_closed)
    return;

#ifdef USE_CAPTURE_VIDEO
  if (_captureRunning || _imgCaptureRunning)
#else  // USE_CAPTURE_VIDEO
  if (_imgCaptureRunning)
#endif // USE_CAPTURE_VIDEO
  {
    if (_index == 0)
      if (_textOverlay)
        _textOverlay->setText(_statsString, "");
  }
  else
  {
    _fps++;
    _currentTime = SDL_GetTicks();
    if (_currentTime > _lastTime + 500)
    {
      int step = __YARS_GET_CONTINUOUS_STEP;

      double rt = (double)(step - _lastStep) / ((double)__YARS_GET_SIMULATOR_FREQUENCY);
      // double f    = (double)_fps;
      double diff = 1000.0 / ((double)(_currentTime - _lastTime));

      // f  =  f * diff;
      rt = rt * diff;
      _fpsString.str("");

      _fpsString << std::fixed << std::setprecision(2) << rt << " RT\n";
      // _fpsString << std::fixed << std::setprecision(2) << f << " FPS";
      if (_index == 0 && _textOverlay)
        _textOverlay->setText(_statsString, _fpsString.str());
      _lastTime = _currentTime;
      _lastStep = step;
      _fps = 0;
    }
  }

  __osd();

  // Capture BEFORE swap so writeContentsToFile reads the rendered backbuffer
  if (_imgCaptureRunning && _visible)
    __captureImageFrame();

  // Swap SDL buffers
#ifdef __APPLE__
  // With several windows the current one is the one drawn last.
  SDL_GL_MakeCurrent(_sdlWindow, _glContext);
#endif
  SDL_GL_SwapWindow(_sdlWindow);
}

void SdlWindow::handleEvent(SDL_Event &event)
{
  if (_closed)
    return;

  if (event.window.windowID != _windowID)
    return;

  switch (event.type)
  {
  case SDL_MULTIGESTURE:
    cout << "multi gesture" << endl;
    break;
  case SDL_KEYDOWN:
    switch (event.key.keysym.sym)
    {
    case SDLK_ESCAPE:
      // Escape: quit the simulation (same as the window close button).
      __YARS_SET_EXIT(true);
      _closed = true;
      break;
    case SDLK_LSHIFT:
    case SDLK_RSHIFT:
      _shiftPressed = true;
      break;
    case SDLK_RCTRL:
    case SDLK_LCTRL:
      _ctrlPressed = true;
      break;
    case SDLK_RALT:
    case SDLK_LALT:
      _altPressed = true;
      break;
    case SDLK_LGUI:
      _metaPressed = true;
      break;
    default:
      break;
    }
    __processKeyEvent(event.key.keysym.sym, event.key.keysym.mod);
    break;
  case SDL_KEYUP:
    _shiftPressed = false;
    _ctrlPressed = false;
    _altPressed = false;
    _metaPressed = false;
    break;

  case SDL_MOUSEMOTION:
    if (_mousePressed)
    {
      if (_metaPressed && !_altPressed)
      {
        _cameraVelocity[0] += -event.motion.xrel * FACTOR;
        _cameraVelocity[2] += -event.motion.yrel * FACTOR;
      }
      if (!_metaPressed && _altPressed)
      {
        _cameraVelocity[1] += event.motion.yrel * FACTOR;
      }
      if (!_metaPressed && !_altPressed)
      {
        _camAngularVelocity.x += event.motion.xrel * 10.0 * FACTOR;
        _camAngularVelocity.y += event.motion.yrel * 10.0 * FACTOR;
      }
    }
    break;
  case SDL_MOUSEBUTTONUP:
    _mousePressed = false;
    break;
  case SDL_MOUSEBUTTONDOWN:
    _mousePressed = true;
    break;
  case SDL_WINDOWEVENT:
    switch (event.window.event)
    {
    case SDL_WINDOWEVENT_SHOWN:
      _visible = true;
      break;
    case SDL_WINDOWEVENT_CLOSE:
      // The simulation ends when the last window is closed, see YarsViewModel.
      __hide();
      break;
    case SDL_WINDOWEVENT_RESIZED:
    case SDL_WINDOWEVENT_SIZE_CHANGED:
    case SDL_WINDOWEVENT_DISPLAY_CHANGED: // it may have more or fewer pixels per point
      __fitToWindow();
      break;
    }
    // case SDL_MULTIGESTURE:
  case SDL_FINGERUP:
    __handleFingerUp(event);
    // case SDL_FINGERMOTION:
  case SDL_FINGERDOWN:
    __handleFingerDown(event);
    break;
  }
}

void SdlWindow::__hide()
{
  _closed = true;
  SDL_HideWindow(_sdlWindow);
  _window->setActive(false); // Ogre need not draw it any more
}

void SdlWindow::__fitToWindow()
{
  int width = 0;
  int height = 0;
  SDL_GetWindowSize(_sdlWindow, &width, &height); // in points
  if (width == 0 || height == 0)
    return;
  _window->resize(width, height);
  _window->windowMovedOrResized();
  const Ogre::Real aspectRatio = Ogre::Real(_viewport->getActualWidth()) / Ogre::Real(_viewport->getActualHeight());
  _camera->setAspectRatio(aspectRatio);
  __fitText();
}

SdlWindow::~SdlWindow()
{
  // cout << "destructor" << endl;
  // SDL_DestroyWindow(_sdlWindow);
  // SDL_Quit();
}

static const int SAMPLES_PER_PIXEL = 4;

int SdlWindow::_nrOfWindows = 0;

bool SdlWindow::__willFilm()
{
  if (_imgCaptureRunning)
    return true;
#ifdef USE_CAPTURE_VIDEO
  return __YARS_GET_USE_CAPTURE_CL || Data::instance()->current()->screens()->recording()->size() > 0;
#else  // USE_CAPTURE_VIDEO
  return false;
#endif // USE_CAPTURE_VIDEO
}

void SdlWindow::__setupSDL()
{
  SDL_Init(SDL_INIT_EVERYTHING);
  // SDL_Init(SDL_INIT_VIDEO);

  // Set OpenGL context attributes - use OpenGL 3.3 CORE with custom shaders
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
  SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
  SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
  SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
  // Smooth edges. Ogre is asked for the same below.
  SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 1);
  SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, SAMPLES_PER_PIXEL);
#ifdef __APPLE__
  // All windows show the same scene, so they need the same meshes and textures.
  SDL_GL_SetAttribute(SDL_GL_SHARE_WITH_CURRENT_CONTEXT, _index > 0 ? 1 : 0);
#endif

  // All pixels of a screen with a high resolution are used, unless pictures are
  // saved: those have exactly the size that was asked for, from the first to the
  // last one.
  Uint32 flags = SDL_WINDOW_SHOWN | SDL_WINDOW_OPENGL;
  if (!__willFilm())
    flags |= SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI;

  if (__YARS_GET_USE_WINDOW_GEOMETRY)
  {
    _sdlWindow = SDL_CreateWindow(_windowConfiguration->name.c_str(),
                                  _windowConfiguration->geometry.x(),
                                  _windowConfiguration->geometry.y(),
                                  _windowConfiguration->geometry.width(),
                                  _windowConfiguration->geometry.height(),
                                  flags);
  }
  else
  {
    _sdlWindow = SDL_CreateWindow("YARS 3D Simulation",
                                  SDL_WINDOWPOS_CENTERED,
                                  SDL_WINDOWPOS_CENTERED,
                                  _windowConfiguration->geometry.width(),
                                  _windowConfiguration->geometry.height(),
                                  flags);
  }

  _nrOfWindows++;

  if (_sdlWindow == NULL)
  {
    printf("SDL_CreateWindow failed: %s\n", SDL_GetError());
    return;
  }
  else
  {
    // Make window visible and bring to front on macOS
    SDL_ShowWindow(_sdlWindow);
    SDL_RaiseWindow(_sdlWindow);

#ifdef __APPLE__
    // macOS-specific: Request focus and make window key
    SDL_SetWindowInputFocus(_sdlWindow);
#endif

    // No SDL_UpdateWindowSurface here: it puts a software surface over the
    // window, which hides everything OpenGL draws (black window on macOS).

    // Mark window as visible immediately — SDL_WINDOWEVENT_SHOWN may never fire
    // (e.g. on macOS the event queue may not deliver it before rendering starts)
    _visible = true;
  }

  // Create OpenGL context for all platforms
  _glContext = SDL_GL_CreateContext(_sdlWindow);
  if (_glContext == NULL)
  {
    printf("SDL_GL_CreateContext failed: %s\n", SDL_GetError());
    return;
  }

  // SDL_WarpMouse(800/2, 600/2);
  // SDL_WM_GrabInput(SDL_GRAB_OFF);
  // SDL_ShowCursor(SDL_ENABLE);

  SDL_SysWMinfo syswm_info;
  SDL_VERSION(&syswm_info.version);
  if (!SDL_GetWindowWMInfo(_sdlWindow, &syswm_info))
  {
    printf("SDL_GetWindowWMInfo failed.\n");
    return;
  }

#ifdef __APPLE__
  // I suspect triple buffering is on by default, which makes vsync pointless?
  // except maybe for poorly implemented render loops which will then be forced to wait
  //    ogre_render_window->setVSyncEnabled( false );
#else
  // NOTE: SDL_GL_SWAP_CONTROL was SDL 1.2 and has been retired
  SDL_GL_SetSwapInterval(1);
#endif

  Ogre::NameValuePairList params;
#ifdef __WINDOWS__
  params["externalGLControl"] = "1";
  // only supported for Win32 on Ogre 1.8 not on other platforms (documentation needs fixing to accurately reflect this)
  params["externalGLContext"] = Ogre::StringConverter::toString((unsigned long)_glContext);
  params["externalWindowHandle"] = Ogre::StringConverter::toString((unsigned long)syswm_info.info.win.window);
#endif
#ifdef __linux__
  // params["externalGLControl"] = "1";
  // params["currentGLContext"] = "1";
  params["parentWindowHandle"] = Ogre::StringConverter::toString((unsigned long)syswm_info.info.x11.window);
#endif
#ifdef __APPLE__
  params["externalGLControl"] = "1";
  // only supported for Win32 on Ogre 1.8 not on other platforms (documentation needs fixing to accurately reflect this)
  //    params["externalGLContext"] = Ogre::StringConverter::toString( glcontext );
  params["externalWindowHandle"] = OSX_cocoa_view(syswm_info);
  params["macAPI"] = "cocoa";
  params["macAPICocoaUseNSView"] = "true";
  // Else Ogre cannot change between the contexts of several windows.
  params["currentGLContext"] = "true";
#endif

  params["FSAA"] = std::to_string(SAMPLES_PER_PIXEL);

  // params["displayFrequency"] = 100;

  _ogreHandler = OgreHandler::instance();
  stringstream oss;
  oss << "YARS Render window " << _index;
  _window = _ogreHandler->root()->createRenderWindow(oss.str(),
                                                     _windowConfiguration->geometry.width(),
                                                     _windowConfiguration->geometry.height(),
                                                     false,
                                                     &params);

  _window->setActive(true);

  // NOTE: since we are driving with SDL, we need to keep the Ogre side updated for window visibility
  _window->setVisible(true);

  Ogre::Vector3 pos;
  Ogre::Vector3 lookAt;

  YARS_TO_OGRE(_windowConfiguration->cameraPosition, pos);
  YARS_TO_OGRE(_windowConfiguration->cameraLookAt, lookAt);

  _sceneManager = _ogreHandler->getSceneManager();
  oss.str("");
  oss << "YARS Camera" << _index;
  _camera = _sceneManager->createCamera(oss.str());
  // The nearer the first of the two, the less exact is the depth far away, and
  // surfaces close to each other flicker. The corners of the sky are 7 km away.
  _camera->setNearClipDistance(0.05f);
  _camera->setFarClipDistance(10000.0f);

  // Create camera scene node and attach camera to it (modern OGRE API)
  oss.str("");
  oss << "YARS CameraNode" << _index;
  _cameraNode = _sceneManager->getRootSceneNode()->createChildSceneNode(oss.str());
  _cameraNode->attachObject(_camera);

  // Set initial position and orientation using scene node. Going through
  // __syncCameraEulerFromLookAt + __applyCameraOrientation seeds the FPS
  // camera state from the XML's <camera> block so the first mouse drag
  // operates on the right yaw/pitch baseline.
  _cameraNode->setPosition(pos[0], pos[1], pos[2]);
  _initialCameraPosition = Ogre::Vector3(pos[0], pos[1], pos[2]);
  _initialCameraLookAt   = Ogre::Vector3(lookAt[0], lookAt[1], lookAt[2]);
  __syncCameraEulerFromLookAt(_initialCameraPosition, _initialCameraLookAt);
  __applyCameraOrientation();

  // Hook the "restore initial viewpoint" keyboard shortcut to a lambda
  // that snaps this window's camera back to the XML state. With multiple
  // windows the last registrant wins — fine in practice; the key event
  // is single-target anyway.
  KeyHandler::setRestoreViewpointCallback([this]() {
    _cameraNode->setPosition(_initialCameraPosition);
    __syncCameraEulerFromLookAt(_initialCameraPosition, _initialCameraLookAt);
    __applyCameraOrientation();
    _cameraVelocity     = Ogre::Vector3::ZERO;
    _camAngularVelocity = P3D(0, 0, 0);
    if (_windowConfiguration->useFollow)
    {
      // Drop out of follow so the user actually sees the reset state;
      // otherwise the next frame's follow-mode update overrides it.
      __toggleFollowing();
    }
  });

  const Ogre::Real aspectRatio = Ogre::Real(_windowConfiguration->geometry.width()) / Ogre::Real(_windowConfiguration->geometry.height());
  _camera->setAspectRatio(aspectRatio);

  _viewport = _window->addViewport(_camera);
  Ogre::ColourValue fadeColour(0.1, 0.1, 0.5); // Dark blue background for contrast
  // _sceneManager->setFog(Ogre::FOG_EXP2, fadeColour, 0.001, 500.0, 1000.0);
  _viewport->setBackgroundColour(fadeColour);
  // The text is made for the size of the first window.
  _viewport->setOverlaysEnabled(_index == 0);

  // Use RTSS scheme so SGTechniqueResolverListener generates shaders for GL3+ core profile
  _viewport->setMaterialScheme(Ogre::RTShader::ShaderGenerator::DEFAULT_SCHEME_NAME);

  _windowID = SDL_GetWindowID(_sdlWindow);

  SDL_RecordGesture(-1);
  _window->setActive(true);
  _viewport->update();
  _window->setActive(true);
  _window->setVisible(true);
  // glutSwapBuffers();
}

void SdlWindow::__syncCameraEulerFromLookAt(const Ogre::Vector3 &pos, const Ogre::Vector3 &lookAt)
{
  // Both vectors are already in Ogre world space (Y-up). Decompose the
  // view direction into yaw (around world Y) and pitch (around camera-local
  // X after yaw). Camera's default forward is -Z; after yaw qY and pitch qP
  // the forward vector is (-cos φ sin θ, sin φ, -cos φ cos θ), so:
  //   pitch = asin(forward.y)
  //   yaw   = atan2(-forward.x, -forward.z)
  Ogre::Vector3 viewDir = (lookAt - pos);
  if (viewDir.squaredLength() < 1e-12f)
  {
    _camYaw = Ogre::Radian(0.0f);
    _camPitch = Ogre::Radian(0.0f);
    return;
  }
  viewDir.normalise();
  _camPitch = Ogre::Radian(std::asin(viewDir.y));
  _camYaw   = Ogre::Radian(std::atan2(-viewDir.x, -viewDir.z));
}

void SdlWindow::__applyCameraOrientation()
{
  // Clamp pitch so the camera never looks exactly straight up or down —
  // at the singularity the right vector is undefined and yaw breaks.
  // Leaves enough margin that a top-down XML start (pitch ≈ -π/2) gets
  // nudged just inside the safe region.
  const float maxPitch = Ogre::Math::HALF_PI - 0.01f;
  float p = _camPitch.valueRadians();
  if (p > maxPitch)  p = maxPitch;
  if (p < -maxPitch) p = -maxPitch;
  _camPitch = Ogre::Radian(p);

  Ogre::Quaternion qYaw(_camYaw, Ogre::Vector3::UNIT_Y);
  Ogre::Quaternion qPitch(_camPitch, Ogre::Vector3::UNIT_X);
  _cameraNode->setOrientation(qYaw * qPitch);
}

// The name of the simulator shall be readable without drawing attention.
static const int   LEGEND_HEIGHT  = 14;
static const float LEGEND_OPACITY = 0.55f;

void SdlWindow::setupOSD()
{
  if (_index != 0)
    return;

  Colour osdColour = _data->osdTimeFontColour();
  string osdFont = _data->osdTimeFontName();
  string fontsize;

  stringstream oss;
  oss << "text overlay " << _index;
  if (_index == 0)
  {
    try
    {
      _textOverlay = new TextOverlay(oss.str());
    }
    catch (const std::exception &e)
    {
      std::cerr << "OSD: Failed to create TextOverlay: " << e.what() << std::endl;
      _textOverlay = nullptr;
    }
  }
  oss.str("");
  oss << _data->osdTimeFontSize();
  fontsize = oss.str();
  oss.str("");
  oss << "time " << _index;
  _timeString = oss.str();
  if (_index == 0 && _textOverlay)
    _textOverlay->addTextBox(_timeString, "00d:00h:00m:00s", 10, 10, 100, 20,
                             Ogre::ColourValue(osdColour.red(), osdColour.green(), osdColour.blue(), osdColour.alpha()),
                             osdFont, fontsize);

  oss.str("");
  oss << "stats " << _index;
  _statsString = oss.str();
  if (_index == 0 && _textOverlay)
    _textOverlay->addTextBox(_statsString, "", 10, 40, 100, 20,
                             Ogre::ColourValue(osdColour.red(), osdColour.green(), osdColour.blue(), osdColour.alpha()),
                             _data->osdTimeFontName(), "16");

  osdColour = _data->osdRobotFontColour();
  osdFont = _data->osdRobotFontName();
  oss.str("");
  oss << _data->osdRobotFontSize();
  fontsize = oss.str();
  oss.str("");
  oss << "robot " << _index;
  _robotString = oss.str();
  if (_index == 0 && _textOverlay)
    _textOverlay->addTextBox(_robotString, "", 10, _viewport->getActualHeight() - _data->osdRobotFontHeight() - 10,
                             _data->osdRobotFontWidth(), _data->osdRobotFontHeight(),
                             Ogre::ColourValue(osdColour.red(), osdColour.green(), osdColour.blue(), osdColour.alpha()),
                             osdFont, fontsize);

  oss.str("");
  oss << "legend " << _index;
  _legendString = oss.str();
  if (_index == 0 && _textOverlay)
  {
    _textOverlay->addTextBox(_legendString,
                             "^0YARS, Zahedi", _viewport->getActualWidth() - 10, 10, 15, 10,
                             Ogre::ColourValue(46.0 / 255.0, 72.0 / 255.0, 92.0 / 255.0, LEGEND_OPACITY),
                             "Legend", std::to_string(LEGEND_HEIGHT));
    _textOverlay->alignRight(_legendString);
  }

  _texts = {{_timeString,   _data->osdTimeFontName(),  _data->osdTimeFontSize()},
            {_statsString,  _data->osdTimeFontName(),  16},
            {_robotString,  _data->osdRobotFontName(), _data->osdRobotFontSize()},
            {_legendString, "Legend",                  LEGEND_HEIGHT}};
  __fitText();
  __showText();
}

void SdlWindow::__fitText()
{
  if (_textOverlay == NULL)
    return;

  int width = 0;
  int height = 0;
  SDL_GetWindowSize(_sdlWindow, &width, &height);
  if (height == 0)
    return;
  // Pixels per point: the text shall be as large on a screen with a high
  // resolution as on any other, and as sharp as that screen allows.
  const float scale = (float)_viewport->getActualHeight() / (float)height;

  if (scale != _textScale)
  {
    _textScale = scale;
    _textOverlay->setScale(scale);
    for (const Text &t : _texts)
    {
      const int pixels = (int)round(t.height * scale);
      const std::string font = TextOverlay::fontOfHeight(t.font, pixels);
      __prepareFont(font);
      _textOverlay->setFont(t.id, font, pixels);
    }
  }
  _textOverlay->setPosition(_legendString, _viewport->getActualWidth() - 10 * scale, 10 * scale);
}

void SdlWindow::__showText()
{
  if (_textOverlay == NULL)
    return;
  const bool all = _windowConfiguration->onScreenDisplay;
  _textOverlay->show(_timeString,   all && _windowConfiguration->osdElapsedTime);
  _textOverlay->show(_statsString,  all && _windowConfiguration->osdFramePerSecond);
  _textOverlay->show(_robotString,  all && _windowConfiguration->osdRobotInformation);
  _textOverlay->show(_legendString, all);
}

void SdlWindow::__prepareFont(const std::string &fname)
{
  // Fix font materials: RTSS generates a bad technique (lighting=on, no texture)
  // for font materials. Remove it so the overlay falls back to the base technique
  // (lighting=off, alpha_blend, with font texture) which renders correctly.
  const std::string rtssScheme = Ogre::RTShader::ShaderGenerator::DEFAULT_SCHEME_NAME;
  auto font = Ogre::FontManager::getSingleton().getByName(fname, "General");
  if (!font) return;
  font->load();
  auto mat = font->getMaterial();
  if (!mat) return;
  // Remove any bad RTSS technique
  for (unsigned short t = mat->getNumTechniques(); t-- > 0;) {
    if (mat->getTechnique(t)->getSchemeName() == rtssScheme)
      mat->removeTechnique(t);
  }
  // Ensure base technique pass has correct settings
  if (mat->getNumTechniques() > 0 && mat->getTechnique(0)->getNumPasses() > 0) {
    auto *pass = mat->getTechnique(0)->getPass(0);
    pass->setSceneBlending(Ogre::SBT_TRANSPARENT_ALPHA);
    pass->setDepthCheckEnabled(false);
    pass->setDepthWriteEnabled(false);
    pass->setLightingEnabled(false);
  }
}

void SdlWindow::reset()
{
}

void SdlWindow::quit()
{
#ifdef USE_CAPTURE_VIDEO
  if (_captureRunning)
    __closeMovie();
#endif // USE_CAPTURE_VIDEO
}

void SdlWindow::__processKeyEvent(char chr, int mod)
{
  bool shift = (mod & KMOD_LSHIFT) || (mod & KMOD_RSHIFT);
#ifdef __APPLE__
  bool cmd = (mod & KMOD_LGUI) || (mod & KMOD_RGUI);
#else  // __APPLE__
  bool cmd = (mod & KMOD_LCTRL) || (mod & KMOD_RCTRL);
#endif // __APPLE__
  bool alt = (mod & KMOD_LALT) || (mod & KMOD_RALT);

  switch (KeyHandler::instance()->handleKeyEvent(alt, cmd, shift, chr))
  {
  case YarsKeyFunction::Quit:
    // Ctrl-X: quit the simulation. The KeyHandler::exitSimulation() function
    // was already invoked by handleKeyEvent via the shortcut function pointer
    // and set __YARS_SET_EXIT(true); we also close this window so the GUI
    // tears down cleanly on the next event-pump tick.
    __hide();
    break;
  case YarsKeyFunction::PrintViewPoint:
    ConsoleView::printViewpoint(_windowConfiguration->cameraPosition, _windowConfiguration->cameraLookAt);
    break;
    // #ifdef USE_CAPTURE_VIDEO
    // case YarsKeyFunction::CaptureVideo:
    // __toggleCaptureMovie();
    // break;
    // #endif // USE_CAPTURE_VIDEO
    // case YarsKeyFunction::WriteFrames:
    // __toggleWriteFrames();
    // break;
    // case YarsKeyFunction::VisualiseAxes:
    // _windowConfiguration->visualiseAxes = !_windowConfiguration->visualiseAxes;
    // break;
    // case YarsKeyFunction::OpenNewWindow:
    // __openNewWindow();
    // break;
    // case YarsKeyFunction::SetWindowTitle:
    // __openWindowTitleDialog();
    // break;
    // case YarsKeyFunction::ShowWindowConfigurationDialog:
    // __showDialog();
    // break;
    // case YarsKeyFunction::SetWindowSize:
    // __setWindowSize();
    // break;
    // case YarsKeyFunction::OnScreenDisplay_FramesPerSecond:
    // _windowConfiguration->osdFramePerSecond = !_windowConfiguration->osdFramePerSecond;
    // break;
    // case YarsKeyFunction::OnScreenDisplay_ElapsedTime:
    // _windowConfiguration->osdElapsedTime = !_windowConfiguration->osdElapsedTime;
    // break;
    // case YarsKeyFunction::OnScreenDisplay:
    // _windowConfiguration->onScreenDisplay = !_windowConfiguration->onScreenDisplay;
    // break;
    // case YarsKeyFunction::ToggleTextures:
    // _windowConfiguration->useTextures = !_windowConfiguration->useTextures;
    // break;
  case YarsKeyFunction::ToggleFollowMode:
    __toggleFollowing();
    break;
  case YarsKeyFunction::CloseWindow:
    __hide();
    break;
    // case YarsKeyFunction::ToggleTraces:
    // _windowConfiguration->useTraces = !_windowConfiguration->useTraces;
    // break;
  case YarsKeyFunction::PreviousFollowable:
    __previousFollowable();
    break;
  case YarsKeyFunction::NextFollowable:
    __nextFollowable();
    break;
  case YarsKeyFunction::PreviousFollowMode:
    __previousFollowMode();
    break;
  case YarsKeyFunction::NextFollowMode:
    __nextFollowMode();
    break;
  }
}

void SdlWindow::__previousFollowable()
{
  _windowConfiguration->useFollow = true;
  int nr = Data::instance()->current()->screens()->followables()->size() - 1;
  _followableIndex--;
  if (_followableIndex < 0)
    _followableIndex = nr;
  _followableObject = GET_FOLLOWABLE(_followableIndex);
  _cameraMan->follow(_followableObject);
}

void SdlWindow::__nextFollowable()
{
  _windowConfiguration->useFollow = true;
  int nr = Data::instance()->current()->screens()->followables()->size();
  _followableIndex = (_followableIndex + 1) % nr;
  _followableObject = GET_FOLLOWABLE(_followableIndex);
  _cameraMan->follow(_followableObject);
}

void SdlWindow::__previousFollowMode()
{
  _cameraMan->previousFollowMode();
  if (_windowConfiguration->useFollow)
  {
    _cameraMan->follow(_followableObject);
  }
}

void SdlWindow::__nextFollowMode()
{
  _cameraMan->nextFollowMode();
  if (_windowConfiguration->useFollow)
  {
    _cameraMan->follow(_followableObject);
  }
}

void SdlWindow::__toggleFollowing()
{
  CHECK_IF_THERE_ARE_FOLLOWABLES;
  _windowConfiguration->useFollow = !_windowConfiguration->useFollow;
  if (_followableIndex == -1)
    _followableIndex = 0;
  _followableObject = GET_FOLLOWABLE(_followableIndex);
  if (_windowConfiguration->useFollow)
    _cameraMan->follow(_followableObject);
}

// void SdlWindow::__openNewWindow()
// {
// notifyObservers(_m_newWindow);
// }

void SdlWindow::__toggleWriteFrames()
{
  _imgCaptureRunning = !_imgCaptureRunning;
  if (_imgCaptureRunning)
    __YARS_OPEN_FRAMES_DIRECTORY;
}

#ifdef USE_CAPTURE_VIDEO
void SdlWindow::__toggleCaptureMovie()
{
  _captureRunning = !_captureRunning;
  if (_captureRunning)
  {
    __initMovie();
  }
  else
  {
    __closeMovie();
  }
}
#endif // USE_CAPTURE_VIDEO

#ifdef USE_CAPTURE_VIDEO
void SdlWindow::__initMovie()
{
  _windowConfiguration->getNextCaptureName();
  std::stringstream oss;
  __YARS_OPEN_CAPTURE_DIRECTORY;
  _captureStep = __YARS_GET_SIMULATOR_FREQUENCY / __YARS_GET_CAPTURE_FRAME_RATE;
  _capturedTenMinutes = 6000 * __YARS_GET_CAPTURE_FRAME_RATE;
  // _capturedTenMinutes = 20 * __YARS_GET_CAPTURE_FRAME_RATE;
  uint width = _viewport->getActualWidth();
  uint height = _viewport->getActualHeight();
  oss << __YARS_GET_CAPTURE_DIRECTORY << "/" << _windowConfiguration->captureName;
  string filename = oss.str();

  _captureRunning = true;
  _capturingOffset = __YARS_GET_STEP;
  _frameIndex = 0;

  if (_videoCapture != NULL)
  {
    delete _videoCapture;
  }
  _videoCapture = new VideoCapture();
  _videoCapture->init(width, height, __YARS_GET_CAPTURE_FRAME_RATE, 400, filename);
}

void SdlWindow::__closeMovie()
{
  stringstream oss;
  oss << "render texture " << _index;
  if (Ogre::TextureManager::getSingleton().resourceExists(oss.str()))
    Ogre::TextureManager::getSingleton().remove(oss.str());
  _captureRunning = false;
  _videoCapture->finish();
  delete _videoCapture;
  _videoCapture = NULL;
}

void SdlWindow::__captureMovieFrame()
{
  if (__YARS_GET_STEP % _captureStep != 0)
    return;
  if (__YARS_GET_USE_PAUSE)
    return;
  if (_frameIndex > 0 && _frameIndex % _capturedTenMinutes == 0)
  {
    __closeMovie();
    __initMovie();
  }
  uint width  = _viewport->getActualWidth();
  uint height = _viewport->getActualHeight();

  ConsoleView::printCapturingInformation(_frameIndex);

  // Capture directly from the main render window.
  // PF_R8G8B8A8 on little-endian ARM macOS stores bytes as [A, B, G, R]
  // (Ogre packs 0xRRGGBBAA little-endian). Tell ffmpeg AV_PIX_FMT_ABGR.
  std::vector<uint8_t> buf(width * height * 4);
  Ogre::PixelBox pixelBox(width, height, 1, Ogre::PF_R8G8B8A8, buf.data());
  _window->copyContentsToMemory(Ogre::Box(0, 0, width, height), pixelBox, Ogre::RenderTarget::FB_AUTO);

  _videoCapture->addFrame(buf.data());

  _frameIndex++;
}

#endif // USE_CAPTURE_VIDEO

void SdlWindow::__initRenderFrame()
{
  stringstream oss;
  oss << "render texture " << _index;
  if (!Ogre::TextureManager::getSingleton().resourceExists(oss.str()))
  {
    _renderTexture = Ogre::TextureManager::getSingleton().createManual(oss.str(),
                                                                       Ogre::ResourceGroupManager::DEFAULT_RESOURCE_GROUP_NAME,
                                                                       Ogre::TEX_TYPE_2D,
                                                                       _viewport->getActualWidth(),
                                                                       _viewport->getActualHeight(),
                                                                       0,
                                                                       Ogre::PF_B8G8R8A8,
                                                                       Ogre::TU_RENDERTARGET);

    _pRenderTex = _renderTexture->getBuffer()->getRenderTarget();
    _pRenderTex->addViewport(_camera);

    Ogre::Viewport *vp = _pRenderTex->getViewport(0);
    vp->setClearEveryFrame(true);
    vp->setBackgroundColour(Ogre::ColourValue::Black);
    vp->setOverlaysEnabled(true);
    // Must use RTSS scheme to get shader-generated techniques (GL3+ core profile)
    vp->setMaterialScheme(Ogre::RTShader::ShaderGenerator::DEFAULT_SCHEME_NAME);
  }
}

void SdlWindow::__captureImageFrame()
{
  ConsoleView::printCapturingInformation(_imgCaptureFrameIndex);
  _imgCaptureFrameIndex++;
  stringstream oss;
  string framesDir = __YARS_GET_FRAMES_DIRECTORY;
  oss << framesDir << "/frame_" << setfill('0') << setw(8)
      << _imgCaptureFrameIndex << ".png";
  // Capture directly from the main render window (already rendered by OgreHandler::step)
  try {
    _window->writeContentsToFile(oss.str());
  } catch (const std::exception& e) {
    std::cerr << "FRAME CAPTURE ERROR: " << e.what() << std::endl;
  }
}

void SdlWindow::captureVideo()
{
#ifdef USE_CAPTURE_VIDEO
  if (_captureRunning)
    __captureMovieFrame();
#endif // USE_CAPTURE_VIDEO
  if (_imgCaptureRunning)
    __captureImageFrame();
}

#ifdef USE_CAPTURE_VIDEO
bool SdlWindow::captureRunning()
{
  return _captureRunning;
}
#endif // USE_CAPTURE_VIDEO

void SdlWindow::__osd()
{
  if (_windowConfiguration->osdElapsedTime)
  {
    if (_index == 0 && _textOverlay)
      _textOverlay->setText(_timeString, OSD::getElapsedTimeString());
  }
  if (_windowConfiguration->osdRobotInformation)
  {
    std::stringstream oss;
    DataRobots *robots = Data::instance()->current()->robots();
    for (std::vector<DataRobot *>::iterator m = robots->begin(); m != robots->end(); m++)
    {
      DataController *controller = (*m)->controller();
      if (controller != NULL)
      {
        controller->lockOSD();
        for (std::vector<string>::const_iterator s = controller->s_begin(); s != controller->s_end(); s++)
        {
          oss << *s;
        }
        controller->unlockOSD();
      }
    }
    if (_index == 0 && _textOverlay)
      _textOverlay->setText(_robotString, oss.str(), (int)_viewport->getActualHeight());
  }
}

void SdlWindow::toggleShadows()
{
  _shadowMode = _nextShadowMode % (__SHADOWTYPE_NONE + 1);
  switch (_nextShadowMode)
  {
  case __SHADOWTYPE_STENCIL_ADDITIVE:
    _sceneManager->setShadowTechnique(Ogre::SHADOWTYPE_STENCIL_ADDITIVE);
    Y_INFO("Shadow type stencil additive");
    break;
  case __SHADOWTYPE_STENCIL_MODULATIVE:
    _sceneManager->setShadowTechnique(Ogre::SHADOWTYPE_STENCIL_MODULATIVE);
    Y_INFO("Shadow type stencil modulative");
    break;
  case __SHADOWTYPE_TEXTURE_ADDITIVE:
    _sceneManager->setShadowTechnique(Ogre::SHADOWTYPE_TEXTURE_ADDITIVE);
    _sceneManager->setShadowTextureSize(10240);
    _sceneManager->setShadowTextureCount(1);
    Y_INFO("Shadow type texture additive");
    break;
  case __SHADOWTYPE_TEXTURE_ADDITIVE_INTEGRATED:
    _sceneManager->setShadowTechnique(Ogre::SHADOWTYPE_TEXTURE_ADDITIVE_INTEGRATED);
    _sceneManager->setShadowTextureSize(10240);
    _sceneManager->setShadowTextureCount(1);
    Y_INFO("Shadow type texture additive integrated");
    break;
  case __SHADOWTYPE_TEXTURE_MODULATIVE:
    _sceneManager->setShadowTechnique(Ogre::SHADOWTYPE_TEXTURE_MODULATIVE);
    _sceneManager->setShadowTextureSize(10240);
    _sceneManager->setShadowTextureCount(1);
    Y_INFO("Shadow type texture modulative");
    break;
  case __SHADOWTYPE_TEXTURE_MODULATIVE_INTEGRATED:
    _sceneManager->setShadowTechnique(Ogre::SHADOWTYPE_TEXTURE_MODULATIVE_INTEGRATED);
    _sceneManager->setShadowTextureSize(10240);
    _sceneManager->setShadowTextureCount(1);
    Y_INFO("Shadow type texture modulative integrated");
    break;
  case __SHADOWTYPE_NONE:
    _sceneManager->setShadowTechnique(Ogre::SHADOWTYPE_NONE);
    Y_INFO("Shadow type texture none");
    break;
  }
  _nextShadowMode = (_nextShadowMode + 1) % (__SHADOWTYPE_NONE + 1);
}

#ifdef USE_CAPTURE_VIDEO
void SdlWindow::startCaptureVideo()
{
  _captureRunning = true;
  __initMovie();
}

void SdlWindow::stopCaptureVideo()
{
  _captureRunning = false;
  __closeMovie();
}
#endif // USE_CAPTURE_VIDEO

bool SdlWindow::visible()
{
  return _visible;
}

void SdlWindow::__handleFingerUp(SDL_Event &event)
{
  // Rotation detected
  //  if( fabs( event.mgesture.dTheta ) > 3.14 / 180.0 )
  //  {
  //  cout << "Rotation detected: " << event.mgesture.dTheta << endl;
  //  }
  //  if( fabs( event.mgesture.dDist ) > 0.002 )
  //  {
  //  cout << "Zoom detected: " << event.mgesture.dDist << endl;
  //  }
}

void SdlWindow::__handleFingerDown(SDL_Event &event)
{
  // Rotation detected
  //  if( fabs( event.mgesture.dTheta ) > 3.14 / 180.0 )
  //  {
  //  cout << "Rotation detected: " << event.mgesture.dTheta << endl;
  //  }
  //  if( fabs( event.mgesture.dDist ) > 0.002 )
  //  {
  //  cout << "Zoom detected: " << event.mgesture.dDist << endl;
  //  }
}

void SdlWindow::setAdded()
{
  _added = true;
}

bool SdlWindow::added()
{
  return _added;
}

bool SdlWindow::closed()
{
  return _closed;
}

void SdlWindow::close()
{
  _pRenderTex = NULL; // might have to be removed from ogre first
  // &_renderTexture = NULL; // might have to removed from ogre first

  _window = NULL;       // might have to be removed from ogre first
  _camera = NULL;       // might have to be removed from ogre first
  _viewport = NULL;     // might have to be removed from ogre first
  _sceneManager = NULL; // might have to be removed from ogre first
  _ogreHandler = NULL;  // might have to be removed from ogre first

  SDL_DestroyWindow(_sdlWindow);

  // It ends SDL for all windows, so only the last one may call it.
  if (--_nrOfWindows == 0)
    SDL_Quit();
}
