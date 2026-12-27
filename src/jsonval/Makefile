INCLUDE_CJSON = 1
INCLUDE_UTILS = 0
include ../common/config.mk

TARGET = jsonval
CFLAGS := $(CFLAGS) -Os
# The shared recipe links with g++: leave out libstdc++, which isn't used.
LDFLAGS := $(LDFLAGS) -Wl,--as-needed

include ../common/commands.mk
include ../common/recipes.mk
