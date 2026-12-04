#!/usr/bin/env bash
set -e
cd tpl/module/src/main/cpp

if [ -f Build/Android.mk ]; then echo "mk ja existe"; exit 0; fi

IMGROOT=$(find . -name 'imgui.h' -not -path '*/backends/*' | head -1 | xargs -r dirname)
if [ -z "$IMGROOT" ]; then
  echo "ERRO: imgui.h nao encontrado. Arvore de diretorios:"
  find . -maxdepth 3 -type d
  exit 1
fi
DOBROOT=$(find . -name 'dobby.h' | head -1 | xargs -r dirname)

INC=".. ../Include ../Headers ../External ${IMGROOT#./} ${IMGROOT#./}/backends"
[ -n "$DOBROOT" ] && INC="$INC ${DOBROOT#./}"

APP=$(ls *.cpp | sed 's|^|../|' | tr '\n' ' ')
IMG=$(find . \( -name 'imgui*.cpp' -o -name 'imgui*.c' \) | sed 's|^\./|../|' | tr '\n' ' ')
DOB=$(find . -path '*Dobby*' \( -name '*.cc' -o -name '*.cpp' \) | sed 's|^\./|../|' | tr '\n' ' ')

mkdir -p Build
{
  echo 'LOCAL_PATH := $(call my-dir)'
  echo 'include $(CLEAR_VARS)'
  echo 'LOCAL_MODULE := dobby'
  echo "LOCAL_SRC_FILES := $DOB"
  echo "LOCAL_C_INCLUDES := $INC"
  echo 'LOCAL_CPPFLAGS := -std=c++17 -fno-exceptions -fno-rtti'
  echo 'include $(BUILD_STATIC_LIBRARY)'
  echo 'include $(CLEAR_VARS)'
  echo 'LOCAL_MODULE := modmenu'
  echo "LOCAL_SRC_FILES := $APP$IMG"
  echo "LOCAL_C_INCLUDES := $INC"
  echo 'LOCAL_CPPFLAGS := -std=c++17 -DIMGUI_IMPL_OPENGL_ES3 -DIMGUI_DEFINE_MATH_OPERATORS'
  echo 'LOCAL_LDLIBS := -llog -landroid -lEGL -lGLESv3'
  echo 'LOCAL_STATIC_LIBRARIES := dobby'
  echo 'include $(BUILD_SHARED_LIBRARY)'
} > Build/Android.mk
printf 'APP_ABI := arm64-v8a armeabi-v7a\nAPP_STL := c++_static\nAPP_PLATFORM := android-24\n' > Build/Application.mk

echo "imgui em: $IMGROOT"
echo "dobby em: ${DOBROOT:-(nao achado)}"
echo '--- fontes ---'; echo "$APP$IMG" | tr ' ' '\n'
echo '--- dobby ---'; echo "$DOB" | tr ' ' '\n'
