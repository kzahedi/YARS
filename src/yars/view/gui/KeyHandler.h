#ifndef __KEY_HANDLER_H__
#define __KEY_HANDLER_H__

#include <yars/configuration/container/KeyboardShortcuts.h>

#include <vector>
#include <map>

#define YARS_KEY_CODE_OFFSET_SHIFT 1000
#define YARS_KEY_CODE_OFFSET_CTRL  2000
#define YARS_KEY_CODE_OFFSET_ALT   4000


struct KeyEventData
{
  FuncPtrVoidVoid function;
  std::string     description;
};

typedef std::map<int, KeyEventData> KeyEventContainer;

class KeyHandler
{
  public:

    static KeyHandler*  instance();
    static void         registerKeyboardShortcuts();
    // Calls what belongs to the key and returns its id. What concerns only one
    // window has no function here, the window does it when it gets the id.
    static int          handleKeyEvent(bool alt, bool ctrl, bool shift, int c);

    // events
    static void         printKeyCommands();
    static void         togglePrintoutFPS();
    static void         togglePause();
    static void         reinitAndResetSimulation();
    static void         toggleRealtimeMode();
    static void         activateSingleStep();
    static void         exitSimulation();
    static void         resetSimSpeed();
    static void         decreaseSimSpeed();
    static void         increaseSimSpeed();
    static void         togglePrintTime();
    static void         toggleSyncedGui();

  protected:
    KeyHandler();
    ~KeyHandler();

  private:
    static void               __toggle(bool *a);

    static KeyHandler        *_me;

    static std::vector<int>   _registeredKeyEventCodes;
    static KeyboardShortcuts *_keyboardShortcuts;
};
#endif // __KEY_HANDLER_H__
