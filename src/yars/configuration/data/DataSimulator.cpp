#include <yars/configuration/data/DataSimulator.h>

#include <yars/defines/defaults.h>
#include <yars/configuration/YarsConfiguration.h>

#include <iostream>

using namespace std;

# define YARS_STRING_CONTROL                   (char*)"control"
# define YARS_STRING_BEHAVIOUR                 (char*)"behaviour"
# define YARS_STRING_FREQUENCY                 (char*)"frequency"
# define YARS_STRING_AUTO_RESET                (char*)"reset"
# define YARS_STRING_SEED                      (char*)"seed"
# define YARS_STRING_SOLVER                    (char*)"solver"
# define YARS_STRING_POSITIVE_NON_ZERO_INTEGER (char*)"positive_non_zero_integer_definition"

# define YARS_STRING_COUNT                     (char*)"count"
# define YARS_STRING_COUNT_DEFINITION          (char*)"count_definition"


DataSimulator::DataSimulator(DataNode *parent)
  : DataNode(parent)
{
  __setSimulatorFrequency(0);
  _randomSeed          = -1;
  _useRandomSeed       = false;
  _iterations          = -1;
  _autoReset           = -1;
  _solverIterations    = DEFAULT_SOLVER_ITERATIONS;
  _controlType         = CONTROL_TYPE_SIMULATOR;
}

DataSimulator::~DataSimulator()
{
  // nothing to be done
}

int DataSimulator::simulatorFrequency()
{
  return _simulatorFrequency;
}

int DataSimulator::iterations()
{
  return _iterations;
}

void DataSimulator::setIterations(int iterations)
{
  _iterations = iterations;
}

int DataSimulator::autoReset()
{
  return _autoReset;
}

void DataSimulator::add(DataParseElement *element)
{
  if(element->opening(YARS_STRING_SIMULATOR))
  {
    int frequency = 0;
    element->set(YARS_STRING_FREQUENCY, frequency);
    __setSimulatorFrequency(frequency);
  }

  // JsonParser has checked the number and that it is given only once.
  if(element->opening(YARS_STRING_SOLVER))
  {
    element->set(YARS_STRING_ITERATIONS, _solverIterations);
  }

  if(element->opening(YARS_STRING_CONTROL))
  {
    __processControlParameters(element);
    _controlType = CONTROL_TYPE_SIMULATOR;
  }

  if(element->closing(YARS_STRING_SIMULATOR))
  {
    current = parent;
  }
}


void DataSimulator::__setSimulatorFrequency(int frequency)
{
  // JsonCheck says so when the default is used
  if(frequency <= 0) frequency = YarsConfiguration::instance()->getDefaultSimulatorFrequency();
  _simulatorFrequency = frequency;
  _stepSize           = 1.0 / ((double) _simulatorFrequency);
}

void DataSimulator::__processControlParameters(DataParseElement *element)
{
  element->set(YARS_STRING_ITERATIONS, _iterations);
  element->set(YARS_STRING_AUTO_RESET, _autoReset);
  element->set(YARS_STRING_SEED,       _randomSeed);
  if(element->attribute(YARS_STRING_SEED) != NULL) _useRandomSeed = true;
}

double DataSimulator::stepSize()
{
  return _stepSize;
}

void DataSimulator::setSimulatorFrequency(int frequency)
{
  _simulatorFrequency = frequency;
}

void DataSimulator::setStepSize(double stepSize)
{
  _stepSize = stepSize;
}

DataSimulator* DataSimulator::copy()
{
  DataSimulator *copy = new DataSimulator(NULL);
  copy->_simulatorFrequency = _simulatorFrequency;
  copy->_iterations         = _iterations;
  copy->_autoReset          = _autoReset;
  copy->_stepSize           = _stepSize;
  copy->_controlType        = _controlType;
  copy->_randomSeed         = _randomSeed;
  copy->_useRandomSeed      = _useRandomSeed;
  copy->_solverIterations   = _solverIterations;
  return copy;
}

int DataSimulator::count()
{
  return _controlType;
}

void DataSimulator::setRandomSeed(int seed)
{
  _randomSeed = seed;
  _useRandomSeed = true;
}

int  DataSimulator::getRandomSeed()
{
  return _randomSeed;
}

bool DataSimulator::useRandomSeed()
{
  return _useRandomSeed;
}

int DataSimulator::getSolverIterations()
{
  return _solverIterations;
}

void DataSimulator::setSolverIterations(int iterations)
{
  _solverIterations = iterations;
}
