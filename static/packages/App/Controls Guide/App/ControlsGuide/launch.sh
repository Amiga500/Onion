#!/bin/sh
# Controls Guide: the default shortcuts in 7 pages, shown by infoPanel (LEFT /
# RIGHT change page, B closes). Page 2 (console keys) depends on the model.
# The pages are made by src/controlsGuide/make_pages.py.
cd "$(dirname "$0")" || exit 1
model=$(cat /tmp/deviceModel 2> /dev/null)
case "$model" in
    283 | 285 | 354) ;;
    *) model=354 ;;
esac
infoPanel --images-json "$(pwd)/images_$model.json"
