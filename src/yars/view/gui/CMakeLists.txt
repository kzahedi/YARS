# Ogre 14 headers come from ${OGRE_ROOT}/include/OGRE/... on both platforms;
# the legacy macOS framework include lines are obsolete.

set(GUI_SOURCES SdlWindow.cpp
                SceneGraph.cpp
                SceneGraphRobotNode.cpp
                SceneGraphGuide.cpp
                SceneGraphMuscleNode.cpp
                SceneGraphObjectFactory.cpp
                SceneGraphCapsuleNode.cpp
                SceneGraphCylinderNode.cpp
                SceneGraphSphereNode.cpp
                SceneGraphLightSourceNode.cpp
                SceneGraphObjectNode.cpp
                SceneGraphShapes.cpp
                SceneGraphBoxNode.cpp
                SceneGraphEnvironmentNode.cpp
                SceneGraphTraceLineObject.cpp
                SceneGraphProximitySensor.cpp
                SceneGraphLDRSensor.cpp
                SceneGraphJointAxisVisualisationNode.cpp
                SceneGraphSoftPlyNode.cpp
                TextOverlay.cpp
                ColoredTextAreaOverlayElement.cpp
                OgreHandler.cpp
                ShadowMapper.cpp
                MaterialManager.cpp
                ShaderManager.cpp
                LightCurve.cpp
                KeyHandler.cpp
                FollowCamera.cpp
                CameraFactory.cpp
                OffsetCam.cpp
                CameraMan.cpp
                OrbitCam.cpp
                CenterOrbitCam.cpp
                TripodCam.cpp
                WindowConfiguration.cpp)

if(YARS_USE_CAPTURE_VIDEO)
  set(GUI_SOURCES ${GUI_SOURCES} VideoCapture.cpp)
  find_package(PkgConfig REQUIRED)
  pkg_check_modules(FFMPEG REQUIRED IMPORTED_TARGET GLOBAL libavformat libavcodec libswscale libavutil)
endif(YARS_USE_CAPTURE_VIDEO)

set(GUI_SOURCES ${GUI_SOURCES} SceneGraphMeshNode.cpp SceneGraphPlyNode.cpp)

if(APPLE)
  add_library(YarsGUI ${LIBRARY_TYPE} ${GUI_SOURCES} OSX_wrap.mm)
else(APPLE)
  add_library(YarsGUI ${LIBRARY_TYPE} ${GUI_SOURCES})
endif(APPLE)

if(YARS_USE_CAPTURE_VIDEO)
  # Whoever links YarsGUI gets the libraries of FFmpeg after it, as GNU ld needs it.
  target_link_libraries(YarsGUI PkgConfig::FFMPEG)
endif(YARS_USE_CAPTURE_VIDEO)


