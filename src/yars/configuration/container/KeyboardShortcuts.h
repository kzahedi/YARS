#ifndef __KEYBOARD_SHORTCUTS_H__
#define __KEYBOARD_SHORTCUTS_H__

#include "KeyboardShortcut.h"

#include <string>
#include <vector>
#include <iostream>

using namespace std;

namespace YarsKeyFunction
{
  enum Keys
  {
    NoKeyFound                      = -1,
    DecreaseSimSpeed                = 1,
    IncreaseSimSpeed                = 2,
    NextFollowMode                  = 3,
    NextFollowable                  = 4,
    OnScreenDisplay                 = 5,
    OnScreenDisplay_ElapsedTime     = 6,
    OnScreenDisplay_FramesPerSecond = 7,
    CloseWindow                     = 9,
    Pause                           = 10,
    PreviousFollowMode              = 11,
    PreviousFollowable              = 12,
    PrintKeyboardShortcuts          = 13,
    PrintTime                       = 14,
    PrintViewPoint                  = 15,
    Quit                            = 16,
    Realtime                        = 17,
    Reset                           = 18,
    ResetSimSpeed                   = 19,
    RestoreViewpoint                = 20,
    SingleStep                      = 24,
    ToggleFollowMode                = 25,
    ToggleSyncedGui                 = 27,
  };
}

class KeyboardShortcuts
{
  public:
    KeyboardShortcuts();

    void process();
    KeyboardShortcut* get(bool alt, bool ctrl, bool shift, int c);

    KeyboardShortcut quit;
    KeyboardShortcut reset;
    KeyboardShortcut pause;
    KeyboardShortcut realtime;
    KeyboardShortcut printTime;
    KeyboardShortcut singleStep;
    KeyboardShortcut restoreViewpoint;
    KeyboardShortcut decreaseSimSpeed;
    KeyboardShortcut increaseSimSpeed;
    KeyboardShortcut resetSimSpeed;
    KeyboardShortcut printKeyboardShortcuts;

    KeyboardShortcut closeWindow;
    KeyboardShortcut onScreenDisplay_FramesPerSecond;
    KeyboardShortcut onScreenDisplay_ElapsedTime;
    KeyboardShortcut onScreenDisplay;
    KeyboardShortcut printViewPoint;
    KeyboardShortcut toggleFollowMode;
    KeyboardShortcut previousFollowable;
    KeyboardShortcut nextFollowable;
    KeyboardShortcut previousFollowMode;
    KeyboardShortcut nextFollowMode;

    void toString(string *s);

    // KeyboardShortcut toggleDrawMode;
  private:

    void __initialiseSimKeyboardShortcut(KeyboardShortcut* ks);

    std::vector<KeyboardShortcut*> _keys;
};

#endif // __KEYBOARD_SHORTCUTS_H__
