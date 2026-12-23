# Uses no Onion common utilities and no MI or SDL library.
INCLUDE_UTILS=0
include ../common/config.mk

TARGET = skip_mi_wait
# clock_gettime may live in librt with older Linux cross-toolchains.
LDFLAGS := $(LDFLAGS) -lrt

include ../common/commands.mk
include ../common/recipes.mk
