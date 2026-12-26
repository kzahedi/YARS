#ifndef __OGRE_HANDLER_H__
#define __OGRE_HANDLER_H__

#include <yars/view/gui/SceneGraph.h>
#include <yars/view/gui/TextOverlay.h>

#include <OGRE/Ogre.h>
#include <OGRE/RenderSystems/GL3Plus/OgreGL3PlusPlugin.h>
#include <OGRE/Plugins/ParticleFX/OgreParticleFXPlugin.h>
#include <OGRE/RTShaderSystem/OgreRTShaderSystem.h>
#include <OGRE/Plugins/STBICodec/OgreSTBICodec.h>

#include <atomic>
#include <functional>
#include <memory>

namespace yars {

class ShadowMapper;

class OgreHandler
{
public:
  static OgreHandler *instance();
  ~OgreHandler();

  Ogre::SceneManager *getSceneManager();
  Ogre::Root *root();

  void setupSceneManager();
  void setupResources();

  /**
   * Draws the present state. "aim" is called when all bodies have their places and before the picture is drawn. If it
   * gives false, the bodies are placed again, because they moved on too far in the meantime.
   */
  void step(std::function<bool()> aim = nullptr);
  void reset();

  /**
   * In a recording, the clouds and the traces move with the simulated time, otherwise with the clock. It is on from the
   * start if the command line asks for a video or for pictures.
   */
  void setRecording(bool recording);

private:
  OgreHandler();
  void __draw();
  void __setupShadows();

  static OgreHandler *_me;

  Ogre::Root *_root;
  Ogre::SceneManager *_sceneManager;
  Ogre::SceneNode *_rootNode;
  SceneGraph *_sceneGraph;
  Ogre::RTShader::ShaderGenerator *_shaderGenerator;
  Ogre::MaterialManager::Listener *_materialListener{nullptr};
  std::unique_ptr<ShadowMapper> _shadowMapper;
  std::atomic<bool> _recording;
  unsigned long _drawnStep{0};
  bool _clockStopped{false};
  // TextOverlay        *_textOverlay;
};

} // namespace yars

#endif // __OGRE_HANDLER_H__
