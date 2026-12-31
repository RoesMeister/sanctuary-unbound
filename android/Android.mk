SU_ROOT := $(call my-dir)/..
include $(SDL_ROOT)/Android.mk
LOCAL_PATH := $(SU_ROOT)
include $(CLEAR_VARS)
LOCAL_MODULE := main
LOCAL_SRC_FILES := src/fmt/fs.c src/fmt/sprite.c src/fmt/animdata.c src/fmt/txt.c src/fmt/dcc.c src/fmt/cof.c src/fmt/dt1.c src/fmt/ds1.c src/fmt/flac.c src/fmt/ttf.c src/main.c src/video.c src/input.c src/font.c src/ui.c src/charanim.c src/map.c src/world.c src/jobs.c src/bot.c src/strings.c src/lang.c src/items.c src/itemstats.c src/cube.c src/skills.c src/sequences.c src/missiles.c src/overlays.c src/audio.c src/cinema.c src/units.c src/menu.c src/controls.c src/game.c src/net.c src/compat.c src/dmath.c src/steamui.c
LOCAL_SHARED_LIBRARIES := SDL2
LOCAL_CFLAGS := -std=gnu99 -DD2_TOUCH -fsigned-char -ffp-contract=off -DD2_VERSION=\"v0.604\" -Wno-error=format-security
LOCAL_LDLIBS := -lm -llog
# Windows NDK dependency files can miss header changes on incremental builds.
# Recompile the game objects together whenever a shared layout changes.
ifneq ($(strip $(TARGET_OBJS)),)
$(addprefix $(TARGET_OBJS)/$(LOCAL_MODULE)/,$(LOCAL_SRC_FILES:.c=.o)): $(wildcard $(SU_ROOT)/src/*.h $(SU_ROOT)/src/fmt/*.h)
endif
include $(BUILD_SHARED_LIBRARY)
