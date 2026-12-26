#include "LightCurve.h"

#include <OGRE/RTShaderSystem/OgreShaderFunction.h>
#include <OGRE/RTShaderSystem/OgreShaderProgram.h>
#include <OGRE/RTShaderSystem/OgreShaderProgramSet.h>

namespace yars {

using namespace Ogre::RTShader;

const Ogre::String LightCurve::TYPE = "YARS_LightCurve";
const float LightCurve::FULL = 2.5f;

class LightCurveFactory : public SubRenderStateFactory
{
public:
  const Ogre::String &getType() const override { return LightCurve::TYPE; }

protected:
  SubRenderState *createInstanceImpl() override { return OGRE_NEW LightCurve(); }
};

void LightCurve::install(ShaderGenerator *generator)
{
  if (generator->getSubRenderStateFactory(TYPE) == nullptr)
    generator->addSubRenderStateFactory(OGRE_NEW LightCurveFactory());
  generator->getRenderState(Ogre::MSN_SHADERGEN)->addTemplateSubRenderState(generator->createSubRenderState(TYPE));
}

bool LightCurve::createCpuSubPrograms(ProgramSet *programs)
{
  Program *program = programs->getCpuProgram(Ogre::GPT_FRAGMENT_PROGRAM);
  Function *main = program->getMain();

  ParameterPtr out = main->resolveOutputParameter(Parameter::SPC_COLOR_DIFFUSE);
  ParameterPtr in = main->getInputParameter(Parameter::SPC_COLOR_DIFFUSE);
  if (!in)
    in = main->getLocalParameter(Parameter::SPC_COLOR_DIFFUSE);
  if (!in)
    return false;
  ParameterPtr emissive = program->resolveParameter(Ogre::GpuProgramParameters::ACT_SURFACE_EMISSIVE_COLOUR);

  program->addDependency("YARSLib_LightCurve");

  // After the lights (+ 1) and before the textures, which take the light from "in".
  auto stage = main->getStage(FFP_PS_COLOUR_BEGIN + 2);
  stage.callFunction("YARS_LightCurve", {In(emissive).xyz(), In(FULL), InOut(out).xyz()});
  stage.assign(out, in);
  return true;
}

} // namespace yars
