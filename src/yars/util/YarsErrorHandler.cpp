#include "YarsErrorHandler.h"

#include <iostream>
#include <stdlib.h>
#include <stdio.h>
#include <stdarg.h>

#include <vector>

YarsErrorHandler *YarsErrorHandler::_me = NULL;

YarsErrorHandler::YarsErrorHandler()
{
}

YarsErrorHandler *YarsErrorHandler::instance()
{
  if (_me == NULL)
  {
    _me = new YarsErrorHandler();
  }
  return _me;
}

string YarsErrorHandler::message()
{
  return str();
}

void YarsErrorHandler::push()
{
  cerr << instance()->str() << endl;
  exit(-1);
}

void YarsErrorHandler::push(string message)
{
  (*instance()) << message;
  push();
}

void YarsErrorHandler::push(const char *message, ...)
{
  va_list ap, again;
  va_start(ap, message);
  va_copy(again, ap); // vsnprintf uses up its arguments
  const int length = vsnprintf(NULL, 0, message, ap);
  va_end(ap);

  std::vector<char> buffer(length < 0 ? 1 : length + 1, '\0');
  if (length > 0)
    vsnprintf(buffer.data(), buffer.size(), message, again);
  va_end(again);

  (*instance()) << buffer.data();
  push();
}
