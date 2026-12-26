#ifndef __DATA_COLOUR_FACTORY_H__
#define __DATA_COLOUR_FACTORY_H__

#include <yars/types/Colour.h>

#include <stdio.h>
#include <stdlib.h>

# define DCF_YARS_STRING_VALUE (char*)"value"

class DataColourFactory
{
  public:
    static void set(Colour& color, DataParseElement *element, string attribute = DCF_YARS_STRING_VALUE)
    {
      string value;
      element->set(attribute, value);
      set(color, value);
    }

    static void set(Colour& color, string value)
    {
      // Accept CSS-style "#RRGGBB[AA]" (canonical in JSON configs) as
      // well as the bare "RRGGBB[AA]" hex form.
      if(value.length() > 0 && value[0] == '#') value = value.substr(1);
      // Anything else leaves the colour as it is (JsonCheck says so).
      if(value.length() < 6 || value.find_first_not_of("0123456789abcdefABCDEF") < 6) return;
      const bool hasAlpha = value.length() == 8 && value.find_first_not_of("0123456789abcdefABCDEF") == string::npos;

      color.setRed(__part(value, 0));
      color.setGreen(__part(value, 2));
      color.setBlue(__part(value, 4));
      color.setAlpha(hasAlpha ? __part(value, 6) : 1.0);
    }

  private:
    static double __part(const string &value, size_t index)
    {
      return ((double)strtol(value.substr(index, 2).c_str(), NULL, 16)) / (double)255;
    }
};

#endif // __DATA_COLOUR_FACTORY_H__
