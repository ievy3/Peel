#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Build the APK in Git Bash on Windows or in a Linux shell. The core comes from build-core.sh.
#   work=<directory> build.sh
# $work holds core-src, build-gl, banana-ui (src, rnds), zest, freetype, libpng and fonts. See docs/android.ko.md.
set -euo pipefail
export PYTHONUTF8=1
unset MSYS_NO_PATHCONV
here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
root=$(cd "$here/../.." && pwd)
: "${work:=/d/PeelAndroidBuild}" "${SDK:=/d/Android/Sdk}" "${JAVA_HOME:=/d/Android/jdk-17}"
# 30501 = first beta of 0.3.5, 30601 = first of 0.3.6. Each release needs a higher CODE than the last.
: "${VERSION:=0.3.6-beta1}" "${CODE:=30601}"
ndk=$(ls -d "$SDK"/ndk/27.* | tail -n 1); tools=$(ls -d "$SDK"/build-tools/* | tail -n 1)
jar=$(ls "$SDK"/platforms/*/android.jar | tail -n 1)
bin=$(echo "$ndk"/toolchains/llvm/prebuilt/*/bin)
exe=; [[ $bin != *windows* ]] || exe=.exe
java=$JAVA_HOME/bin/java$exe
# x86_64 is only for the emulator, which cannot run all ARM code.
: "${ABI:=arm64-v8a}"
case $ABI in
    arm64-v8a) triple=aarch64-linux-android cpu=(-march=armv8-a -mtune=cortex-a76) suffix= ;;
    x86_64) triple=x86_64-linux-android cpu=(-msse4.2) suffix=-x86_64 ;;
esac
out=$work/app$suffix; obj=$work/obj$suffix; rm -rf "$out"; mkdir -p "$obj"
python "$here/stage.py" "$work/banana-ui" "$work/core-src" "$work/zest" "$out"
cd "$out"
s=standalone core=$work/core-src
# Windows programs need D:/ paths, also in variables.
native() { if [[ -n $exe ]]; then cygpath -m "$1"; else echo "$1"; fi; }
core=$(native "$core") host=$(native "$here/host") w=$(native "$work"); obj=$(native "$obj")
target=(--target=${triple}28 "${cpu[@]}" -fPIC -g -ffunction-sections -fdata-sections)
link=(-Wl,--gc-sections -Wl,-z,max-page-size=16384 -Wl,--build-id=sha1)
app=("${target[@]}" -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers -include "$host/compat.h"
     -DPEEL_PLATFORM_CONFIG='"platform.h"' -I"$(native "$here")" -I"$host"
     -Iinc -I"$w/freetype/include" -I"$w/libpng" -I"$obj/png-inc" -I"$core/externals/xxHash" -I"$core/externals/zstd/lib")
cc() { "$bin/clang$exe" "$@"; }
cxx() { "$bin/clang++$exe" "$@"; }

# Third-party libraries: once.
if [[ ! -f $obj/libpng.a || ! -f $obj/libpeel_freetype.so || ! -f $obj/libzstd.a ]]; then
    mkdir -p "$obj/png-inc" "$obj/png" "$obj/zstd"
    cp "$work/libpng/pnglibconf.h.prebuilt" "$obj/png-inc/pnglibconf.h"
    (cd "$obj/png"; "$bin/clang$exe" "${target[@]}" -O2 -I../png-inc -I"$w/libpng" -c \
        "$w"/libpng/png{,error,get,mem,pread,read,rio,rtran,rutil,set,simd,trans,wio,write,wtran,wutil}.c
     "$bin/llvm-ar$exe" rcs ../libpng.a ./*.o)
    (cd "$obj/zstd"; "$bin/clang$exe" "${target[@]}" -O2 -DZSTD_DISABLE_ASM -c "$core"/externals/zstd/lib/{common,compress,decompress}/*.c
     "$bin/llvm-ar$exe" rcs ../libzstd.a ./*.o)
    # Peel's fonts are TrueType files. Leave the other formats out.
    printf 'FT_USE_MODULE(FT_%s)\n' 'Module_Class, autofit_module_class' 'Driver_ClassRec, tt_driver_class' \
        'Module_Class, psnames_module_class' 'Module_Class, sfnt_module_class' 'Renderer_Class, ft_smooth_renderer_class' |
        sed 's/FT_USE_MODULE(\(FT_[A-Za-z_]*\), \(.*\))/FT_USE_MODULE( \1, \2 )/' > "$obj/ftmodules.h"
    f=$w/freetype/src
    cc "${target[@]}" -O2 -shared -Wl,-soname,libpeel_freetype.so -Wl,-z,max-page-size=16384 -Wl,--no-undefined -DFT2_BUILD_LIBRARY \
        "-DFT_CONFIG_MODULES_H=<ftmodules.h>" -I"$obj" -I"$w/freetype/include" -o "$obj/libpeel_freetype.so" \
        "$f"/base/{ftsystem,ftinit,ftdebug,ftbase,ftbbox,ftbitmap,ftglyph,ftmm,ftstroke,ftsynth}.c \
        "$f"/autofit/autofit.c "$f"/gzip/ftgzip.c "$f"/lzw/ftlzw.c "$f"/psnames/psnames.c "$f"/sfnt/sfnt.c "$f"/smooth/smooth.c \
        "$f"/truetype/truetype.c -lz
fi

mkdir -p o lib/lib/$ABI
tools_dir=$core/externals/libadrenotools
libs=lib/lib/$ABI
pids=()
bg() { "$@" & pids+=($!); }
for n in kms audio input host display driver; do
    bg cxx "${app[@]}" -I"$tools_dir/include" -DPEEL_HOST -std=c++20 -O2 -c "$host/$n.cpp" -o "o/$n.o"
done
ui=(-std=c++17 -Os -Ibanana/ui -Istandalone)
bg cxx "${app[@]}" -std=c++20 -Os -I"$core/src" -I"$core/externals/fmt/include" -c $s/play-card/keyboard.cpp -o o/keyboard.o
bg cxx "${app[@]}" "${ui[@]}" -c $s/library.cpp -o o/library.o
bg cxx "${app[@]}" "${ui[@]}" -c $s/vendor/rom3ds_icon.cpp -o o/icon.o
bg cxx "${app[@]}" "${ui[@]}" -c banana/ui/src/colors.cpp -o o/colors.o
bg cxx "${app[@]}" "${ui[@]}" -c banana/ui/src/input.cpp -o o/uinput.o
bg cxx "${app[@]}" "${ui[@]}" -c banana/ui/rnds/RndsRaster.cpp -o o/raster.o
bg cxx "${app[@]}" -std=c++17 -Os -c $s/play-card/card.cpp -o o/card.o
bg cxx "${app[@]}" -std=c++17 -Os -I"$core/externals" -c $s/play-card/rooms.cpp -o o/rooms.o
game=(-O2 -I$s/play-card -I"$w/zest" -I"$core/externals/libretro-common/libretro-common/include")
bg cc "${app[@]}" "${game[@]}" -c $s/front/peel.c -o o/peel.o
bg cc "${app[@]}" "${game[@]}" -c "$w/zest/light/framegen.c" -o o/framegen.o
# Achievements: the engine of Peel-Achievements over the offline runtime of rcheevos (test-device/ach).
r=$s/ach/rcheevos ach=()
for f in $r/src/rcheevos/*.c $r/src/rc_compat.c $r/src/rc_util.c $r/src/rhash/md5.c; do
    ach+=("o/ach_$(basename "$f" .c).o"); bg cc "${target[@]}" -Os -w -I$r/include -c "$f" -o "${ach[-1]}"
done
ach+=(o/ach_trigger_check.o o/ach_achievements.o o/ach_achievements_c.o)
bg cc "${target[@]}" -Os -Wall -Wextra -I$r/include -I$r/src/rcheevos -c $s/ach/engine/src/trigger_check.c -o o/ach_trigger_check.o
for f in achievements achievements_c; do
    bg cxx "${target[@]}" -std=c++17 -Os -Wall -Wextra -I$s/ach/engine/include -I$r/include -I$s/ach/shim -I"$core/externals/json" \
        -c $s/ach/engine/src/$f.cpp -o o/ach_$f.o
done
bg cc "${target[@]}" -fPIE -pie -O2 -Wall "$host/proxy.c" -o $libs/libpeel_proxy.so -Wl,-z,max-page-size=16384
# libadrenotools (BSD-2-Clause): opens Android's Vulkan loader with another Adreno driver. ARM only.
if [[ $ABI = arm64-v8a ]]; then
    l=$tools_dir/lib/linkernsbypass
    hook=("${target[@]}" -fvisibility=hidden -O2 -I"$tools_dir/include" -I"$tools_dir" -I"$l")
    for f in "$l"/{android_linker_ns,elf_soname_patcher}.cpp "$tools_dir"/src/driver.cpp; do
        bg cxx "${hook[@]}" -I"$tools_dir/src" -std=c++20 -c "$f" -o "o/tools_$(basename "$f" .cpp).o"
    done
    bg cxx "${hook[@]}" -std=c++20 -c "$tools_dir/src/hook/hook_impl.cpp" -o o/hook_impl.o
    bg cc "${hook[@]}" -c "$tools_dir/src/hook/main_hook.c" -o o/main_hook.o
fi
failed=0; for p in "${pids[@]}"; do wait "$p" || failed=1; done
[[ $failed = 0 ]] || { echo "Compile errors" >&2; exit 1; }
hosto=(o/{kms,audio,input,host,driver}.o) sys=(-lEGL -lGLESv3 -laaudio -landroid -llog -lz -lm -ldl)
adreno=()
if [[ $ABI = arm64-v8a ]]; then
    adreno=(o/tools_{driver,android_linker_ns,elf_soname_patcher}.o)
    cxx "${target[@]}" "${link[@]}" -shared -Wl,-soname,libhook_impl.so -o $libs/libhook_impl.so o/hook_impl.o \
        o/tools_{android_linker_ns,elf_soname_patcher}.o -landroid -llog -ldl
    cc "${target[@]}" "${link[@]}" -shared -Wl,-soname,libmain_hook.so -Wl,-z,global -o $libs/libmain_hook.so o/main_hook.o -L$libs -lhook_impl
fi
hosto+=("${adreno[@]}")
cxx "${target[@]}" "${link[@]}" -shared -Wl,-soname,libpeel_library.so -Wl,--no-undefined -o $libs/libpeel_library.so "${hosto[@]}" \
    o/{display,keyboard,library,icon,colors,uinput,raster}.o "$obj/libpng.a" "$obj/libzstd.a" "$obj/libpeel_freetype.so" "${sys[@]}"
cxx "${target[@]}" "${link[@]}" -shared -Wl,-soname,libpeel_game.so -Wl,--no-undefined -o $libs/libpeel_game.so "${hosto[@]}" \
    o/{peel,framegen,card,rooms,keyboard}.o "${ach[@]}" "$obj/libpng.a" "${sys[@]}"
cp "$obj/libpeel_freetype.so" "$(echo "$ndk"/toolchains/llvm/prebuilt/*/sysroot/usr/lib/$triple/libc++_shared.so)" $libs/
core_so=$work/build-gl$suffix/bin/Release/azahar_libretro.so
if [[ -f $core_so ]]; then cp "$core_so" $libs/libazahar_libretro.so; else echo "No core for $ABI" >&2; [[ $ABI != arm64-v8a ]]; fi
core_so=$work/build-vk$suffix/bin/Release/azahar_libretro.so
if [[ -f $core_so ]]; then cp "$core_so" $libs/libazahar_vulkan_libretro.so; else echo "No Vulkan core for $ABI" >&2; fi
for f in $libs/*.so; do "$bin/llvm-strip$exe" --strip-unneeded "$f"; done

a=assets/app; mkdir -p $a/share/banana/fonts $a/share/rnds/fonts res/drawable
cp "$work"/fonts/Inter-*.ttf $a/share/banana/fonts/; cp "$work"/fonts/fusion-*.ttf $a/share/rnds/fonts/
cp "$work"/fonts/*LICENSE* $a/runtime/licenses/
cp "$tools_dir/LICENSE" $a/runtime/licenses/libadrenotools.txt; cp "$work/freetype/docs/FTL.TXT" $a/runtime/licenses/FreeType.txt; cp "$work/libpng/LICENSE.md" $a/runtime/licenses/libpng.txt
x=$work/vk/core-src/externals l=$a/runtime/licenses
cp "$root/drivers/vulkan/driver/licenses/GPL-2.0.txt" $l/Azahar-GPL-2.0.txt
cp "$ndk/NOTICE" $l/Android-NDK.txt # libc++
cp "$x/glslang/LICENSE.txt" $l/glslang.txt; cp "$x/spirv-tools/LICENSE" $l/SPIRV-Tools.txt; cp "$x/sirit/sirit/LICENSE.txt" $l/sirit.txt
cp "$x/vma/LICENSE.txt" $l/VulkanMemoryAllocator.txt; cp "$x/vulkan-headers/LICENSE.md" $l/Vulkan-Headers.txt
cp "$root/test-device/ach/rcheevos/LICENSE" $l/rcheevos.txt; cp "$root/test-device/ach/engine/LICENSE" $l/Peel-Achievements.txt
echo "$VERSION" > $a/VERSION
cp -r "$here"/app/res/* res/
"$tools/aapt2$exe" compile --dir res -o res.zip
"$tools/aapt2$exe" link -o base.apk -I "$(native "$jar")" --manifest "$(native "$here/app/AndroidManifest.xml")" \
    --version-name "$VERSION" --version-code "$CODE" --java gen -A assets res.zip
mkdir classes dex
sources=(); for f in "$here"/app/java/io/github/ievy3/peel/*.java; do sources+=("$(native "$f")"); done
"$JAVA_HOME/bin/javac$exe" -nowarn -source 11 -target 11 -Xlint:-options -encoding UTF-8 -cp "$(native "$jar")" -d classes \
    "${sources[@]}" gen/io/github/ievy3/peel/R.java
"$java" -cp "$(native "$tools/lib/d8.jar")" com.android.tools.r8.D8 --release --min-api 28 --lib "$(native "$jar")" --output dex \
    $(find classes -name '*.class')
python - <<'PY'
import zipfile, pathlib
with zipfile.ZipFile('base.apk', 'a', zipfile.ZIP_DEFLATED) as z:
    z.write('dex/classes.dex', 'classes.dex')
    for p in sorted(pathlib.Path('lib/lib').rglob('*.so')):
        z.write(p, p.relative_to('lib').as_posix())
PY
"$tools/zipalign$exe" -f 4 base.apk aligned.apk
cp aligned.apk "$w/Peel-Android-v$VERSION$suffix-unsigned.apk"   # for sign.py, which makes the release
key=$work/debug.keystore
[[ -f $key ]] || "$JAVA_HOME/bin/keytool$exe" -genkeypair -keystore "$(native "$key")" -storepass android -keypass android \
    -alias peel -dname CN=Peel-debug -keyalg RSA -keysize 2048 -validity 10000 2>/dev/null
"$java" -jar "$(native "$tools/lib/apksigner.jar")" sign --ks "$(native "$key")" --ks-pass pass:android \
    --v4-signing-enabled false --out "$w/Peel-Android-v$VERSION$suffix-debug.apk" aligned.apk
ls -l "$w/Peel-Android-v$VERSION$suffix"-*.apk
