# Screen Lab: the screen's test pictures, by Amiga500
INCLUDE_UTILS=0
INCLUDE_CJSON=0

all: screenlab screenlab_libretro.so

include ../common/config.mk

TARGET = screenlab

CFLAGS := $(CFLAGS) -std=gnu11 -Wextra
LDFLAGS := $(LDFLAGS) -lSDL -lSDL_ttf -lpthread -ldl -lm

include ../common/commands.mk
include ../common/recipes.mk

# "As in a game": the same pictures, given to RetroArch by a core
screenlab_libretro.so: core/core.c patterns.h
	@$(CC) $(CFLAGS) -fPIC -shared -s -o "$@" core/core.c -lm
	@mv -f "$@" "$(BUILD_DIR)/$@"
