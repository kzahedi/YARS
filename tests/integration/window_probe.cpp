// Loaded into a running yars by test_pictures.py (DYLD_INSERT_LIBRARIES,
// LD_PRELOAD). It stands in front of SDL_GL_SwapWindow, which YARS calls once
// for each picture. So a test can count pictures and act as the person at the
// window, and YARS itself needs no switches for tests.
//
//   YARS_PROBE_LOG    file for the time of each picture in s, one per line
//   YARS_PROBE_MOUSE  N: the mouse moves over the window during ten pictures after the Nth
//   YARS_PROBE_CLOSE  S: the close button is pressed S seconds after the first picture

#include <SDL2/SDL.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>

#ifndef __APPLE__
#include <dlfcn.h>
#endif

static double number(const char *name)
{
  const char *value = getenv(name);
  return value ? atof(value) : -1;
}

static void windowEvent(Uint32 window, Uint32 type)
{
  SDL_Event event;
  SDL_zero(event);
  event.type = type;
  if (type == SDL_MOUSEMOTION)
    event.motion.windowID = window;
  if (type == SDL_WINDOWEVENT)
  {
    event.window.windowID = window;
    event.window.event = SDL_WINDOWEVENT_CLOSE;
  }
  SDL_PushEvent(&event);
}

static void picture(SDL_Window *window)
{
  static const char *name = getenv("YARS_PROBE_LOG");
  static FILE *log = name ? fopen(name, "w") : nullptr;
  static const double mouse = number("YARS_PROBE_MOUSE");
  static const double close = number("YARS_PROBE_CLOSE");
  static const auto start = std::chrono::steady_clock::now();
  static int pictures = 0;
  static bool closed = false;

  const double time = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
  pictures++;
  if (log)
  {
    fprintf(log, "%.6f\n", time);
    fflush(log);
  }
  if (mouse >= 0 && pictures > mouse && pictures <= mouse + 10)
    for (int i = 0; i < 5; i++)
      windowEvent(SDL_GetWindowID(window), SDL_MOUSEMOTION);
  if (close >= 0 && time >= close && !closed)
  {
    // SDL sends both when the last window is closed.
    windowEvent(SDL_GetWindowID(window), SDL_WINDOWEVENT);
    windowEvent(0, SDL_QUIT);
    closed = true;
  }
}

#ifdef __APPLE__

static void swapWindow(SDL_Window *window)
{
  SDL_GL_SwapWindow(window);
  picture(window);
}

__attribute__((used, section("__DATA,__interpose"))) static const struct
{
  void (*replacement)(SDL_Window *);
  void (*original)(SDL_Window *);
} interpose = {swapWindow, SDL_GL_SwapWindow};

#else

extern "C" void SDL_GL_SwapWindow(SDL_Window *window)
{
  static const auto original = reinterpret_cast<void (*)(SDL_Window *)>(dlsym(RTLD_NEXT, "SDL_GL_SwapWindow"));
  original(window);
  picture(window);
}

#endif
