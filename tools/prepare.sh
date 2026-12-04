#!/usr/bin/env bash
set -e
cd tpl/module/src/main/cpp
if [ -f Build/Android.mk ]; then echo "mk ja existe"; exit 0; fi
mkdir -p Build
APP=$(ls *.cpp | sed 's|^|../|' | tr '\n' ' ')
IMG=$(find Include \( -name 'imgui*.cpp' -o -name 'imgui*.c' \) | sed 's|^|../|' | tr '\n' ' ')
DOB=$(find External/Dobby \( -name '*.cc' -o -name '*.cpp' \) | sed 's|^|../|' | tr '\n' ' ')
{
  echo 'LOCAL_PATH := $(call my-dir)'
  echo 'include $(CLEAR_VARS)'
  echo 'LOCAL_MODULE := dobby'
  echo "LOCAL_SRC_FILES := $DOB"
  echo 'LOCAL_C_INCLUDES := $(LOCAL_PATH)/../External/Dobby $(LOCAL_PATH)/../External/Dobby/include $(LOCAL_PATH)/../External/Dobby/source'
  echo 'LOCAL_CPPFLAGS := -std=c++17 -fno-exceptions -fno-rtti'
  echo 'include $(BUILD_STATIC_LIBRARY)'
  echo 'include $(CLEAR_VARS)'
  echo 'LOCAL_MODULE := modmenu'
  echo "LOCAL_SRC_FILES := $APP$IMG"
  echo 'LOCAL_C_INCLUDES := $(LOCAL_PATH)/.. $(LOCAL_PATH)/../Include $(LOCAL_PATH)/../Include/backends $(LOCAL_PATH)/../Headers $(LOCAL_PATH)/../External $(LOCAL_PATH)/../External/Dobby'
  echo 'LOCAL_CPPFLAGS := -std=c++17 -DIMGUI_IMPL_OPENGL_ES3 -DIMGUI_DEFINE_MATH_OPERATORS'
  echo 'LOCAL_LDLIBS := -llog -landroid -lEGL -lGLESv3'
  echo 'LOCAL_STATIC_LIBRARIES := dobby'
  echo 'include $(BUILD_SHARED_LIBRARY)'
} > Build/Android.mk
printf 'APP_ABI := arm64-v8a armeabi-v7a\nAPP_STL := c++_static\nAPP_PLATFORM := android-24\n' > Build/Application.mk
echo '--- fontes ---'; echo "$APP$IMG" | tr ' ' '\n'
echo '--- dobby ---'; echo "$DOB" | tr ' ' '\n'
