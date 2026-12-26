#include "LoggingModuleObject.h"

#include <iostream>
#include <sstream>

LoggingModuleObject::LoggingModuleObject(DataLoggingObject *data)
{
  _object = data->object();
  _name   = _object->name();
  _data   = data;
  setPrecision(data->precision());
}

void LoggingModuleObject::useVariable(string variable)
{
  if     (variable == "x")     addMethod(&LoggingModule::getObjectX);
  else if(variable == "y")     addMethod(&LoggingModule::getObjectY);
  else if(variable == "z")     addMethod(&LoggingModule::getObjectZ);
  else if(variable == "alpha") addMethod(&LoggingModule::getObjectAlpha);
  else if(variable == "beta")  addMethod(&LoggingModule::getObjectBeta);
  else if(variable == "gamma") addMethod(&LoggingModule::getObjectGamma);
  else
  {
    // A column without values would move all others
    cerr << "WARNING: logging of object '" + _name + "': use is \"" + variable +
            "\", but must be one of x, y, z, alpha, beta, gamma — it is left out\n";
    return;
  }
  _variables.push_back(_name + " " + variable);
}
