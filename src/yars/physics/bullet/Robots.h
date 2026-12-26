#ifndef __ROBOTS_H__
#define __ROBOTS_H__

#include "Robot.h"

#include <vector>
#include <memory>

using namespace std;

class Robots : public std::vector<std::unique_ptr<Robot>>
{
  public:
    Robots();
    ~Robots() = default;

    void prePhysicsUpdate();
    void postPhysicsUpdate();
    void controllerUpdate();
    void reset();

    bool isReset();
    bool isQuit();

  private:
    bool _reset;
    bool _quit;

};

#endif // __ROBOTS_H__

