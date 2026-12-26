// Drives a curve with the C++ clients, resets, drives it again, and says what the
// sensors report, to the last bit. test_communication.py starts it.
//
//   cpp_client_tcp  <working directory> <arguments of yars> <folder of yars with a / at the end>
//   cpp_client_pipe <name of the pipe>

#ifdef USE_PIPE
#  include "../../contrib/namedPipeClientCom/YarsNamedPipeCom.h"
#else
#  include "../../contrib/cppClientCom/YarsClientCom.h"
#endif

#include <stdio.h>

#define RUNS  3
#define STEPS 10

#ifdef USE_PIPE

static void set(YarsNamedPipeCom &com, int motor, double value) { com.setJointValue(value, motor); }

static void print(YarsNamedPipeCom &com)
{
  for(int i = 0; i < com.numberOfSensors(); i++)
  {
    for(int j = 0; j < (int)com.getSensorDimension(i); j++)
    {
      double value;
      com.getSensorValue(&value, i, j);
      printf(" %a", value);
    }
  }
}

#else

static void set(YarsClientCom &com, int motor, double value) { com.setActuatorValue(motor, value); }

static void print(YarsClientCom &com)
{
  for(int i = 0; i < com.numberOfSensorsValues(); i++) printf(" %a", com.getSensorValue(i));
}

#endif

int main(int argc, char **argv)
{
#ifdef USE_PIPE
  if(argc != 2) return 2;
  YarsNamedPipeCom com;
  com.init(argv[1]);
#else
  if(argc != 4) return 2;
  YarsClientCom com;
  com.init(argv[1], argv[2], argv[3]);
#endif

  for(int run = 0; run < RUNS; run++)
  {
    set(com, 0, 0);
    set(com, 1, 0);
    com.sendReset();
    com.update();
    set(com, 0, 0.6);
    set(com, 1, 0.2);
    for(int step = 0; step < STEPS; step++)
    {
      com.update();
      printf("client %d:", run);
      print(com);
      printf("\n");
      fflush(stdout);
    }
  }
  com.sendQuit();
  printf("client end\n");
  return 0;
}
