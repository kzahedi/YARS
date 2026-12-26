#include "SceneGraphShapes.h"

#include <cmath>

// The triangles between two rows of points that were added in turns, one from each row.
static void strip(Ogre::ManualObject *object, int first, int points)
{
  for (int i = first; i < first + points - 2; i += 2)
  {
    object->triangle(i, i + 1, i + 2);
    object->triangle(i + 1, i + 3, i + 2);
  }
}

void SceneGraphShapes::tube(Ogre::ManualObject *object, double bottom, double bottomRadius, double top, double topRadius,
                            int quality)
{
  double delta = 2.0 * M_PI / (double)quality;

  object->begin("body", Ogre::RenderOperation::OT_TRIANGLE_LIST);
  for (int i = 0; i <= quality; i++)
  {
    double x = sin(delta * i);
    double y = cos(delta * i);
    double u = (double)i / (double)quality;

    object->position(x * bottomRadius, y * bottomRadius, bottom);
    object->normal(x, y, 0);
    object->textureCoord(u, 1);

    object->position(x * topRadius, y * topRadius, top);
    object->normal(x, y, 0);
    object->textureCoord(u, 0);
  }
  strip(object, 0, 2 * (quality + 1));
  object->end();
}

void SceneGraphShapes::plate(Ogre::ManualObject *object, double z, double radius, bool up, int quality)
{
  double delta = 2.0 * M_PI / (double)quality;

  object->begin(up ? "top" : "bottom", Ogre::RenderOperation::OT_TRIANGLE_LIST);
  object->position(0, 0, z);
  object->normal(0, 0, up ? 1 : -1);
  object->textureCoord(0.5, 0.5);
  for (int i = 0; i <= quality; i++)
  {
    double x = sin(delta * i);
    double y = cos(delta * i);
    object->position(x * radius, y * radius, z);
    object->normal(0, 0, up ? 1 : -1);
    object->textureCoord(x * 0.5 + 0.5, y * 0.5 + 0.5);
  }
  for (int i = 1; i <= quality; i++)
  {
    if (up) object->triangle(0, i + 1, i);
    else    object->triangle(0, i, i + 1);
  }
  object->end();
}

void SceneGraphShapes::dome(Ogre::ManualObject *object, double z, double radius, bool up, int quality)
{
  double delta = 2.0 * M_PI / (double)quality;
  double side = up ? 1.0 : -1.0;
  int rings = quality / 2;

  object->begin(up ? "top" : "bottom", Ogre::RenderOperation::OT_TRIANGLE_LIST);
  for (int i = 1; i <= rings; i++)
  {
    for (int j = 0; j <= quality; j++)
    {
      // The lower one of the two points comes first, so that the triangles face outwards.
      for (int k : {up ? i - 1 : i, up ? i : i - 1})
      {
        double c = cos(delta * 0.5 * k);
        double nx = sin(delta * j) * c;
        double ny = cos(delta * j) * c;
        double nz = side * sin(delta * 0.5 * k);
        object->position(nx * radius, ny * radius, z + nz * radius);
        object->normal(nx, ny, nz);
        object->textureCoord(nx * 0.5 + 0.5, ny * 0.5 + 0.5);
      }
    }
    strip(object, (i - 1) * 2 * (quality + 1), 2 * (quality + 1));
  }
  object->end();
}
