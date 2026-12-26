#ifndef __LIGHT_CURVE_H__
#define __LIGHT_CURVE_H__

#include <OGRE/Ogre.h>
#include <OGRE/RTShaderSystem/OgreRTShaderSystem.h>
#include <OGRE/RTShaderSystem/OgreShaderFFPRenderState.h>

namespace yars {

/**
 * The last step of the lighting. The lights together are more than a surface
 * can show. Cut off at white, everything within 70 degrees of the sun would
 * look the same, and a ball flat. The curve leaves the dark half as it is and
 * brings all that is brighter together below white, see YARSLib_LightCurve.glsl.
 *
 * Ogre cuts off after each light. So the lights are given to it as parts of
 * FULL, and multiplied again here.
 */
class LightCurve : public Ogre::RTShader::SubRenderState
{
public:
  static const Ogre::String TYPE;
  static const float FULL;

  /** Makes the type known to the shader generator and adds it to all materials with lighting. */
  static void install(Ogre::RTShader::ShaderGenerator *generator);

  const Ogre::String &getType() const override { return TYPE; }
  int getExecutionOrder() const override { return Ogre::RTShader::FFP_LIGHTING + 1; }
  void copyFrom(const Ogre::RTShader::SubRenderState &) override {}
  bool preAddToRenderState(const Ogre::RTShader::RenderState *, Ogre::Pass *source, Ogre::Pass *) override
  {
    return source->getLightingEnabled();
  }

protected:
  bool createCpuSubPrograms(Ogre::RTShader::ProgramSet *programs) override;
};

} // namespace yars

#endif // __LIGHT_CURVE_H__
