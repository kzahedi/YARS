add_compile_definitions(YARS_INSTALL_PATH="${CMAKE_INSTALL_PREFIX}")
# Absolute repo root, used by OgreHandler::initialiseResources to locate
# ext/ogre/install/Media (Ogre's shadow textures) regardless of cwd.
# For a package that is used on another computer: shaders and Ogre's media are looked for in the folder YARS is started in, like
# meshes and materials, and not where it was built. scripts/release/macos.sh lays the folder out like this.
option(YARS_PORTABLE "Do not look for files where YARS was built" OFF)
if(YARS_PORTABLE)
  add_compile_definitions(YARS_SOURCE_DIR=".")
else()
  add_compile_definitions(YARS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
endif()

if(YARS_EXAMPLES)
  add_definitions(-DWITH_EXAMPLES)
endif(YARS_EXAMPLES)

if(YARS_USE_VISUALISATION)
  add_definitions(-DUSE_VISUALISATION)
ENDif(YARS_USE_VISUALISATION)

if(YARS_USE_CAPTURE_VIDEO)
  add_definitions(-DUSE_CAPTURE_VIDEO)
ENDif(YARS_USE_CAPTURE_VIDEO)

if(YARS_USE_GL_CALL_LIST_WORKAROUND)
  add_definitions(-DUSE_glCallList_WORKAROUND)
endif(YARS_USE_GL_CALL_LIST_WORKAROUND)

IF(YARS_USE_SOFT_BODIES)
  add_definitions(-DUSE_SOFT_BODIES)
endif(YARS_USE_SOFT_BODIES)

IF(YARS_USE_OGRE)
  add_definitions(-DUSE_OGRE)
endif(YARS_USE_OGRE)

IF(YARS_USE_SHADOW_MAPS)
  add_definitions(-DUSE_SHADOW_MAPS)
endif(YARS_USE_SHADOW_MAPS)

IF(MINGW)
  add_definitions(-DXML_LIBRARY)
ENDIF(MINGW)

