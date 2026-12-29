#!/bin/sh
# The SigmaStar SDK is not needed: small stand-in headers cover what mini2d.c uses.
set -eu
cd "$(dirname "$0")/.."
T=build/screen-test
mkdir -p "$T"
cat > "$T/mi_sys.h" <<'H'
#pragma once
#include <stdint.h>
typedef uint64_t MI_PHY; typedef uint16_t MI_U16;
#define TRUE 1
int MI_SYS_Init(void); int MI_SYS_Exit(void);
int MI_SYS_MMA_Alloc(void *,unsigned,MI_PHY *); int MI_SYS_MMA_Free(MI_PHY);
int MI_SYS_Mmap(MI_PHY,unsigned,void **,int); int MI_SYS_Munmap(void *,unsigned);
int MI_SYS_FlushInvCache(void *,unsigned); int MI_SYS_MemsetPa(MI_PHY,unsigned,unsigned);
H
cat > "$T/mi_gfx.h" <<'H'
#pragma once
#include "mi_sys.h"
typedef struct {MI_PHY phyAddr;int eColorFmt;unsigned u32Width,u32Height,u32Stride;} MI_GFX_Surface_t;
typedef struct {int s32Xpos,s32Ypos;unsigned u32Width,u32Height;} MI_GFX_Rect_t;
typedef struct {MI_GFX_Rect_t stClipRect;int eSrcDfbBldOp,eRotate;} MI_GFX_Opt_t;
enum {E_MI_GFX_FMT_ARGB8888,E_MI_GFX_DFB_BLD_ONE,E_MI_GFX_ROTATE_180};
int MI_GFX_Open(void); int MI_GFX_Close(void); int MI_GFX_WaitAllDone(int,MI_U16);
int MI_GFX_BitBlit(MI_GFX_Surface_t *,MI_GFX_Rect_t *,MI_GFX_Surface_t *,MI_GFX_Rect_t *,MI_GFX_Opt_t *,MI_U16 *);
H
${HOST_CC:-gcc} -std=gnu11 -O1 -g -I"$T" -I. -Ithird_party tools/test_screen_pages.c \
    -o build/test_screen_pages -lm -lpthread
./build/test_screen_pages
