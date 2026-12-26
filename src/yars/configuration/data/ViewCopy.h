#ifndef __VIEW_COPY_H__
#define __VIEW_COPY_H__

#include <chrono>

/**
 * @brief Keeps the parts of one picture together.
 *
 * The simulation and the window run in two threads. If the window read the
 * poses while the simulation changes them, the parts of one picture would come
 * from different steps. Therefore it reads a copy, which is made between two
 * changes only: by the window, or by the simulation at the end of a change, if
 * the window asked for it in the meantime. So the simulation never waits longer
 * than a copy takes.
 */
class ViewCopy
{
  public:
    /** As long as it lives, the simulation changes what the window shows. */
    class Change
    {
      public:
        Change();
        ~Change();
        Change(const Change &) = delete;
        Change &operator=(const Change &) = delete;
    };

    /**
     * Copies the present state. The window calls this once before each picture.
     *
     * @param atMost how long to wait for the end of a change
     * @return false, if the change took longer. Then the last copy stays.
     */
    static bool renew(std::chrono::milliseconds atMost);

    /** From now on, this thread reads the copy instead of the present state. */
    static void use(bool b) { _inUse = b; }
    static bool inUse()     { return _inUse; }

  private:
    // In the header, because the controllers are linked with some of the data
    // classes only.
    static inline thread_local bool _inUse = false;
};

#endif // __VIEW_COPY_H__
