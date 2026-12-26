#include <yars/logging/Logger.h>


#include <iostream>

using namespace std;

Logger::Logger()
{
}


void Logger::openFile(ofstream &file, const string &name)
{
  file.clear();
  file.open(name.c_str());
  if(!file) cerr << "WARNING: the log file " + name + " cannot be written, nothing is logged there\n";
}

void Logger::addModule(LoggingModule *logger)
{
  _modules.push_back(logger);
}
