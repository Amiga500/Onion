# PDF Reader, by Amiga500, on robcodedev's Poppler (static/build/.tmp_update/lib)
INCLUDE_UTILS=0
INCLUDE_CJSON=0
include ../common/config.mk

TARGET = pdfreader
LIBS_DIR := ../../static/build/.tmp_update/lib

CFLAGS := $(CFLAGS) -std=gnu11 -Wextra -D_FILE_OFFSET_BITS=64
LDFLAGS := $(LDFLAGS) -lSDL -lSDL_ttf -lpthread -ldl -lm -L$(LIBS_DIR) -L$(LIBS_DIR)/parasyte -Wl,-rpath-link,$(LIBS_DIR):$(LIBS_DIR)/parasyte:../../static/build/miyoo/lib \
	-l:libpoppler-glib.so.8 -l:libgobject-2.0.so.0 -l:libglib-2.0.so.0 -l:libcairo.so.2

include ../common/commands.mk
include ../common/recipes.mk
