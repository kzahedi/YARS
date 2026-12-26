#ifndef __DATA_GUIDE_H__
#define __DATA_GUIDE_H__

#include <yars/configuration/data/DataNode.h>
#include <yars/configuration/data/Guide.h>
#include <yars/types/Colour.h>

#include <string>

# define YARS_STRING_GUIDE (char*)"guide"

using namespace std;

/**
 * @brief How the wanted movement of a robot is shown on the ground, and what is wanted at the start.
 *
 * A robot without this element is shown with the values of the constructor as
 * soon as a client sends a target or a path, see Guide.
 */
class DataGuide : public DataNode
{
  public:
    DataGuide(DataNode *parent);

    void add(DataParseElement *element);

    DataGuide* copy() const;

    /** The body that the arrow and the ring follow; empty: the first one of the robot. */
    string object() const     { return _object; }
    /** In m, all widths and the ring follow from it; 0: the height of that body at the start. */
    double size() const       { return _size; }

    bool   useArrow() const   { return _visualise && _useArrow; }
    bool   useRing() const    { return _visualise && _useRing; }
    bool   usePath() const    { return _visualise && _usePath; }
    Colour arrowColour() const { return _arrowColour; }
    Colour ringColour() const  { return _ringColour; }
    Colour pathColour() const  { return _pathColour; }

    /** The arrow is as long as the way that the robot shall go in this time. */
    double seconds() const    { return _seconds; }
    /** Of the line in m; 0: it follows from the size. */
    double pathWidth() const  { return _pathWidth; }

    /** What is wanted at the start and after each reset. */
    const Guide& start() const { return _start; }

  private:
    void __setTarget(int index, double value);

    string _object;
    double _size;
    double _seconds;
    double _pathWidth;
    bool   _visualise;
    bool   _useArrow;
    bool   _useRing;
    bool   _usePath;
    Colour _arrowColour;
    Colour _ringColour;
    Colour _pathColour;
    Guide  _start;
    std::vector<double> _points;
};

#endif // __DATA_GUIDE_H__
