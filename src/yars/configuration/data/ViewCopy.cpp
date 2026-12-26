#include "ViewCopy.h"

#include "Data.h"

#include <condition_variable>
#include <mutex>

namespace
{
struct State
{
  std::mutex              mutex;
  std::condition_variable copied;
  bool                    changing = false;
  bool                    wanted   = false;
};

// Never deleted, because the other thread may still run when the program ends.
State &state()
{
  static State *s = new State();
  return *s;
}

void copy()
{
  if(Data::instance()->current() != NULL) Data::instance()->current()->keepForView();
}
} // namespace

ViewCopy::Change::Change()
{
  State &s = state();
  std::lock_guard<std::mutex> lock(s.mutex);
  s.changing = true;
}

ViewCopy::Change::~Change()
{
  State &s = state();
  std::lock_guard<std::mutex> lock(s.mutex);
  s.changing = false;
  if(s.wanted)
  {
    copy();
    s.wanted = false;
    s.copied.notify_one();
  }
}

bool ViewCopy::renew(std::chrono::milliseconds atMost)
{
  State &s = state();
  std::unique_lock<std::mutex> lock(s.mutex);
  if(!s.changing)
  {
    copy();
    return true;
  }
  s.wanted = true;
  if(s.copied.wait_for(lock, atMost, [&s]() { return !s.wanted; })) return true;
  s.wanted = false;
  return false;
}
