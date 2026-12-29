# Get more themes, by robcodedev and Amiga500
INCLUDE_CJSON=1
include ../common/config.mk

TARGET = themeStore

CFLAGS := $(CFLAGS) -std=gnu11 -Wextra -D_FILE_OFFSET_BITS=64
LDFLAGS := $(LDFLAGS) -lSDL -lSDL_ttf -lpthread -ldl -lm

include ../common/commands.mk
include ../common/recipes.mk
