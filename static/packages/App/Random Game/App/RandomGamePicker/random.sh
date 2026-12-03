#!/bin/sh
echo "> randomGamePicker $*"
sysdir=/mnt/SDCARD/.tmp_update

get_info_value() {
    echo "$1" | grep "$2\b" | awk '{split($0,a,"="); print a[2]}'
}

# The game on a card: its picture, console and name; A plays it, X picks
# another one, B cancels (Amiga500)
while :; do
    result=`randomGamePicker $*`

    if [ $? -eq 99 ]; then
        infoPanel --title "Random Game" --message "No games found\n \nThere are no games to pick from." --auto
        exit 1
    fi

    echo "$result"

    emuname=`get_info_value "$result" emu`
    label=`get_info_value "$result" label`
    rompath=`get_info_value "$result" path`
    imgpath=`get_info_value "$result" img`
    launchpath=`get_info_value "$result" launch`

    infoPanel -t "Random Game" -i "$imgpath" -m "$emuname\n$label" --card --a-label PLAY --x-label ANOTHER
    retcode=$?
    [ $retcode -eq 2 ] || break
done

if [ $retcode -ne 0 ]; then
    echo "canceling random game..."
    rm -f $sysdir/cmd_to_run.sh 2> /dev/null
    exit 1
fi

# Build recent list entry 
recentlist=/mnt/SDCARD/Roms/recentlist.json
recentlist_hidden=/mnt/SDCARD/Roms/recentlist-hidden.json
# On the card, next to the lists: from /tmp the mv over the list is a copy,
# and a power loss during it leaves a cut list (as in runtime.sh).
recentlist_temp=/mnt/SDCARD/Roms/recentlist-temp.json

if [ ! -f $sysdir/config/.showRecents ]; then
    currentrecentlist=$recentlist_hidden
else
    currentrecentlist=$recentlist
fi

if [ -e "$imgpath" ]; then
    recentFileLine="{\"label\":\"$label\",\"rompath\":\"$rompath\",\"imgpath\":\"$imgpath\",\"launch\":\"$launchpath\",\"type\":5}"
else
    recentFileLine="{\"label\":\"$label\",\"rompath\":\"$rompath\",\"launch\":\"$launchpath\",\"type\":5}"
fi

# A new card or profile has no recent list yet: cat failed, the script ended
# with an error and the game it showed was never started.
[ -f "$currentrecentlist" ] || : > "$currentrecentlist"
echo "$recentFileLine" | cat - "$currentrecentlist" > $recentlist_temp && mv $recentlist_temp "$currentrecentlist"

# The game was chosen (cmd_to_run.sh is written): a list that could not be
# updated must not cancel it.
exit 0
