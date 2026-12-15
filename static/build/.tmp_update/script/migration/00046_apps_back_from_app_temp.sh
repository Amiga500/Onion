#!/bin/sh

# Apps left in App.temp by a 4.6.0 app sort cut short (power cut) went
# back to App at the next sort. There is no sort any more (Open MainUI
# 1.2.1 sorts Apps by name), so they are moved back here (Fable review):
# each one whose name is not taken in App. App.temp goes once empty.

SD=${SDCARD_ROOT:-/mnt/SDCARD}

[ -d "$SD/App.temp" ] || exit 0
for dir in "$SD"/App.temp/*/; do
    [ -d "$dir" ] || continue
    name=$(basename "$dir")
    [ -e "$SD/App/$name" ] || mv "$dir" "$SD/App/"
done
rmdir "$SD/App.temp" 2> /dev/null
sync
exit 0
