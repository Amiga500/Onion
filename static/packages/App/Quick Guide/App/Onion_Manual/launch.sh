#!/bin/sh
# The page of the console keys is the model's own (images_<model>.json:
# 283 Mini and Mini v4, 285 Mini Flip, 354 Mini Plus); images.json, with
# the Mini Plus page, for a model it does not know.
dir=/mnt/SDCARD/App/Onion_Manual
json=$dir/images.json
model=
[ -f /tmp/deviceModel ] && read -r model < /tmp/deviceModel
[ -n "$model" ] && [ -f "$dir/images_$model.json" ] && json=$dir/images_$model.json
infoPanel --images-json "$json"
