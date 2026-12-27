#!/bin/zsh
# Packs what macos.sh has built, so that it runs on another Mac from any folder: scripts/release/pack.sh <version>
set -e -o pipefail
cd ${0:a:h}/../..; ROOT=$PWD; OUT=$ROOT/build-release; NAME=yars-$1-macos-arm64; TO=$OUT/$NAME
OGRE=ext/ogre/install; FRAMEWORKS=$OGRE/lib/macosx/Release
rm -rf $TO; mkdir -p $TO/bin $TO/lib/OGRE $TO/ext/ogre/install/Media $TO/licences $TO/docs
cp $OUT/yars/bin/yars $TO/bin/; cp $OUT/yars/lib/*.dylib $TO/lib/
for f in fonts materials meshes xml shaders; do git archive HEAD $f | tar -x -C $TO; done
git archive HEAD ext/ogre/RTShaderLib | tar -x -C $TO; cp -R $OGRE/Media/Main $TO/ext/ogre/install/Media/
for f in Ogre OgreOverlay OgreRTShaderSystem RenderSystem_GL3Plus Plugin_ParticleFX Codec_STBI; do cp -R $FRAMEWORKS/$f.framework $TO/lib/OGRE/; rm -rf $TO/lib/OGRE/$f.framework/Headers $TO/lib/OGRE/$f.framework/Versions/*/Headers; done
for f in BulletDynamics BulletCollision LinearMath BulletSoftBody; do cp ext/bullet/install/lib/lib$f.3.25.dylib $TO/lib/; done
cp $OUT/deps/lib/libSDL2-2.0.0.dylib $TO/lib/
sed 's|^PluginFolder=.*|PluginFolder=../lib/OGRE/|' $OUT/yars/plugins.cfg > $TO/plugins.cfg  # Ogre counts from the folder of the program
cp $OUT/yars/ogre.cfg $TO/; print "# not used" > $TO/resources.cfg
cp LICENSE $TO/licences/YARS.txt; cp ext/ogre-source/LICENSE $TO/licences/Ogre.txt; cp ext/bullet-source/LICENSE.txt $TO/licences/Bullet.txt; cp $OUT/SDL2-*/LICENSE.txt $TO/licences/SDL2.txt; cp $OUT/CLI11-*/LICENSE $TO/licences/CLI11.txt; cp $OUT/freetype-*/docs/FTL.TXT $TO/licences/FreeType.txt
grep -rIl -E '/Users/|/home/|/Volumes/' $TO/xml | while read f; do rm $f; done  # old examples that only work on the computer of whoever wrote them
cp README.md $TO/docs/  # sources of fonts and pictures
# Whatever is linked to a place on this computer is linked to its place in the package instead
set +e +o pipefail  # from here on a command may find nothing to do; the check at the end decides
FILES=($TO/bin/yars $TO/lib/*.dylib $TO/lib/OGRE/*.framework/Versions/[0-9]*/*(.))
for f in $FILES; do
  file $f | grep -q Mach-O || continue
  chmod u+w $f; strip -x $f 2>/dev/null || true
  otool -l $f | awk '/LC_RPATH/{getline;getline;print $2}' | sort -u | while read r; do install_name_tool -delete_rpath $r $f 2>/dev/null; done
  for r in @executable_path/../lib @executable_path/../lib/OGRE; do install_name_tool -add_rpath $r $f 2>/dev/null; done
  otool -L $f | awk 'NR>1{print $1}' | grep '^/' | grep -v '^/System\|^/usr/lib' | while read l; do
    if [[ $l == *.framework/* ]]; then n=@rpath/$(echo $l | grep -o '[^/]*\.framework/.*'); else n=@rpath/${l:t}; fi
    install_name_tool -change $l $n -id $n $f 2>/dev/null || install_name_tool -change $l $n $f 2>/dev/null
  done
  codesign --force --sign - $f 2>/dev/null  # without a name; macOS wants some signature on every program for Apple chips
done
# Nothing may point outside, and no path of this computer may be left
bad=0
for f in $FILES; do
  file $f | grep -q Mach-O || continue
  otool -L $f | awk 'NR>1{print $1}' | grep -v '^/System\|^/usr/lib\|^@rpath' && { echo "OUTSIDE: $f"; bad=1; }
  strings - $f | grep -F -m 3 -e "$ROOT" -e "$HOME" && { echo "PATH OF THIS COMPUTER: $f"; bad=1; }
  codesign --verify $f || bad=1
done
grep -rIl -F -e "$ROOT" -e "$HOME" $TO && bad=1
[ $bad = 0 ] || { echo "not packed"; exit 1; }
tar -czf $OUT/$NAME.tar.gz -C $OUT $NAME; ls -lh $OUT/$NAME.tar.gz | awk '{print $5}'; shasum -a 256 $OUT/$NAME.tar.gz
