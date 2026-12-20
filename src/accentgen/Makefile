INCLUDE_UTILS=0
include ../common/config.mk

TARGET = accentgen
# stb from pngresize; -ffp-contract=off: the same rounding as the
# generator's Python (theme/accent_gen.h)
CFLAGS += -I../pngresize -ffp-contract=off
LDFLAGS += -lm -lz

include ../common/commands.mk
include ../common/recipes.mk
