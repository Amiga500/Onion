#!/bin/sh

# Game core (GLO) keeps one list of cores per ROM extension in
# RetroArch/.retroarch/cores/cache/ext_cores_<ext>.cache. Before 4.6.0-b2
# they were made matching pieces of text (gpSP for .gb, ...): remove them
# once, Game core makes them again with whole extensions. The list of every
# core (core_extensions.cache) is right and stays.

RA_DIR=${RA_DIR:-/mnt/SDCARD/RetroArch/.retroarch}

rm -f "$RA_DIR"/cores/cache/ext_cores_*.cache 2> /dev/null
exit 0
