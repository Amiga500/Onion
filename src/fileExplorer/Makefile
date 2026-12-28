# File Explorer, by Amiga500
INCLUDE_UTILS=0
INCLUDE_CJSON=0
include ../common/config.mk

TARGET = fileexplorer

CFLAGS := $(CFLAGS) -std=gnu11 -Wextra -D_FILE_OFFSET_BITS=64
LDFLAGS := $(LDFLAGS) -lSDL -lSDL_ttf -lpthread -ldl -lm

include ../common/commands.mk
include ../common/recipes.mk
