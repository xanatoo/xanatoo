# SPDX-FileCopyrightText: 2026 Ingo Ruhnke <grumbel@gmail.com>
# SPDX-License-Identifier: GPL-3.0-or-later
#
# libmain.so: xanatoo, linked against the prebuilt SDL3 and the static
# FreeType module (see build-apk.sh, which puts src/, include/ and external/
# next to this file). Network clients use Mbed TLS (tls_mbedtls.cpp), Nostr
# signatures libsecp256k1 (../secp256k1/Android.mk), SQLite,
# FreeType and thumtoo (images, ../thumtoo/Android.mk) are static modules; no FontConfig (font files come from the
# bundled DejaVu and /system/fonts).
LOCAL_PATH := $(call my-dir)
include $(CLEAR_VARS)

LOCAL_MODULE := main
LOCAL_SRC_FILES := \
	$(patsubst $(LOCAL_PATH)/%,%,$(wildcard $(LOCAL_PATH)/src/*.cpp)) \
	external/imgui/imgui.cpp \
	external/imgui/imgui_draw.cpp \
	external/imgui/imgui_tables.cpp \
	external/imgui/imgui_widgets.cpp
LOCAL_C_INCLUDES := \
	$(LOCAL_PATH)/include \
	$(LOCAL_PATH)/external \
	$(LOCAL_PATH)/external/imgui \
	$(LOCAL_PATH)/external/imgui/backends \
	$(LOCAL_PATH)/../SDL/include
LOCAL_CPPFLAGS += -std=c++20 -Wno-psabi -Wall -Wextra -Wno-unused-parameter \
	-O2 \
	-DXANATOO_SDL3=1 -DXANATOO_FFMPEG=1 \
	-DXANATOO_GEMINI=1 -DXANATOO_GOPHER=1 -DXANATOO_SPARTAN=1 \
	-DXANATOO_NEX=1 -DXANATOO_FINGER=1 -DXANATOO_NNTP=1 \
	-DXANATOO_NOSTR=1 -DXANATOO_NOSTR_SECP256K1=1 -DXANATOO_REDDIT=1 \
	-DXANATOO_LEMMY=1 -DXANATOO_MATRIX=1 -DXANATOO_HN=1 -DXANATOO_FORUMS=1 -DXANATOO_YOUTUBE=1 -DXANATOO_VIDEO=1 -DXANATOO_EBOOKS=1 -DXANATOO_FEEDS=1 -DXANATOO_WEB=1 -DXANATOO_WIKIPEDIA=1 -DXANATOO_HTTPS=1 -DXANATOO_MEGA=1 \
	-DXANATOO_FONTCONFIG=0 -DXANATOO_SQLITE=1 -DXANATOO_HTTP_COOKIES=1 -DXANATOO_THUMTOO=1 \
	-DXANATOO_VERSION=\"$(XANATOO_VERSION)\" \
	-DXANATOO_REVISION_DATE=\"$(XANATOO_REVISION_DATE)\"
LOCAL_CPP_FEATURES := exceptions rtti
LOCAL_SHARED_LIBRARIES := SDL3
LOCAL_STATIC_LIBRARIES := freetype sqlite3 mbedtls secp256k1 thumtoo ffmpeg-hls
# FFmpeg's assembly uses direct references to its own internal tables.
LOCAL_LDFLAGS := -Wl,--exclude-libs,libhls.a
LOCAL_LDLIBS := -llog -landroid -lmediandk

include $(BUILD_SHARED_LIBRARY)
