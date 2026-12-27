#!/bin/zsh
# Builds YARS for other Macs with an Apple chip: one folder with everything it needs, packed as build-release/yars-<version>-macos-arm64.tar.gz
#   scripts/release/macos.sh [version]     JOBS=4 says how many compilers work at the same time
# Needs Xcode's command line tools, cmake and pkg-config. Nothing of Homebrew ends up in the package.
set -e -o pipefail
cd ${0:a:h}/../..; ROOT=$PWD; OUT=$ROOT/build-release; DEPS=$OUT/deps; VERSION=${1:-$(git describe --tags --always)}
export MACOSX_DEPLOYMENT_TARGET=14.0 PKG_CONFIG_LIBDIR=$DEPS/lib/pkgconfig; JOBS=${JOBS:-4}
SDL=2.32.10; FREETYPE=2.13.3; CLI11=2.5.0
mkdir -p $OUT; git submodule update --init --depth 1 2>/dev/null || git submodule update --init
PLACE="-ffile-prefix-map=$ROOT=yars"  # no paths of this computer in the programs
OURS=(-DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_DEPLOYMENT_TARGET=$MACOSX_DEPLOYMENT_TARGET -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_IGNORE_PREFIX_PATH=/opt/homebrew -DCMAKE_POLICY_VERSION_MINIMUM=3.5 "-DCMAKE_CXX_FLAGS=$PLACE" "-DCMAKE_C_FLAGS=$PLACE" "-DCMAKE_OBJCXX_FLAGS=$PLACE" "-DCMAKE_OBJC_FLAGS=$PLACE")
build() { name=$1; from=$2; to=$3; shift 3; [ -e $OUT/$name.done ] && return; echo "== $name"; cmake -S $from -B $OUT/$name -DCMAKE_INSTALL_PREFIX=$to $OURS "$@" > $OUT/$name.log 2>&1; cmake --build $OUT/$name -j $JOBS >> $OUT/$name.log 2>&1; cmake --install $OUT/$name >> $OUT/$name.log 2>&1; touch $OUT/$name.done; }
fetch() { [ -d $OUT/$1 ] || { curl -fsSL $2 | tar -xz -C $OUT; }; }

fetch SDL2-$SDL https://github.com/libsdl-org/SDL/releases/download/release-$SDL/SDL2-$SDL.tar.gz
fetch freetype-$FREETYPE https://download.savannah.gnu.org/releases/freetype/freetype-$FREETYPE.tar.gz
fetch CLI11-$CLI11 https://github.com/CLIUtils/CLI11/archive/refs/tags/v$CLI11.tar.gz
build cli11 $OUT/CLI11-$CLI11 $DEPS -DCLI11_BUILD_TESTS=OFF -DCLI11_BUILD_EXAMPLES=OFF -DCLI11_BUILD_DOCS=OFF
build sdl $OUT/SDL2-$SDL $DEPS -DSDL_STATIC=OFF -DSDL_TEST=OFF
build freetype $OUT/freetype-$FREETYPE $DEPS -DFT_DISABLE_PNG=ON -DFT_DISABLE_BROTLI=ON -DFT_DISABLE_HARFBUZZ=ON -DFT_DISABLE_BZIP2=ON -DBUILD_SHARED_LIBS=OFF
# Ogre reads its list of plugins with multimap::find, which need not return the first match. With the C++ library of Xcode 27 it
# does not, the render system is left out, and YARS has no window ("No render systems available").
PATCH=$ROOT/scripts/release/ogre-first-entry.patch
git -C ext/ogre-source apply --reverse --check $PATCH 2>/dev/null || git -C ext/ogre-source apply $PATCH
build ogre ext/ogre-source $ROOT/ext/ogre/install -DCMAKE_PREFIX_PATH=$DEPS -DOGRE_BUILD_COMPONENT_BITES=ON -DOGRE_BUILD_COMPONENT_OVERLAY=ON -DOGRE_BUILD_COMPONENT_RTSHADERSYSTEM=ON -DOGRE_BUILD_SAMPLES=OFF -DOGRE_BUILD_TOOLS=OFF \
  -DOGRE_BUILD_PLUGIN_STBI=ON -DOGRE_BUILD_PLUGIN_FREEIMAGE=OFF -DOGRE_BUILD_PLUGIN_DOT_SCENE=OFF -DOGRE_BUILD_PLUGIN_ASSIMP=OFF -DOGRE_BUILD_RENDERSYSTEM_GL3PLUS=ON -DOGRE_BUILD_RENDERSYSTEM_GL=OFF -DOGRE_BUILD_RENDERSYSTEM_METAL=OFF \
  -DOGRE_INSTALL_PDB=OFF -DOGRE_INSTALL_SAMPLES=OFF -DOGRE_BUILD_DEPENDENCIES=OFF
build bullet ext/bullet-source $ROOT/ext/bullet/install -DBUILD_SHARED_LIBS=ON -DBUILD_BULLET2_DEMOS=OFF -DBUILD_UNIT_TESTS=OFF -DBUILD_CPU_DEMOS=OFF -DBUILD_OPENGL3_DEMOS=OFF -DBUILD_EXTRAS=OFF -DBUILD_PYBULLET=OFF -DUSE_DOUBLE_PRECISION=OFF "-DCMAKE_CXX_FLAGS=-O3 $PLACE"
rm -f $OUT/yars.done; echo "== yars"
cmake -S . -B $OUT/yars $OURS -DCMAKE_PREFIX_PATH=$DEPS -DYARS_PORTABLE=ON > $OUT/yars.log 2>&1
cmake --build $OUT/yars -j $JOBS >> $OUT/yars.log 2>&1; echo built
scripts/release/check.sh
scripts/release/pack.sh $VERSION
