#!/bin/sh
echo "> randomGamePicker $*"
sysdir=/mnt/SDCARD/.tmp_update

# randomGamePicker prints one "key=value" a line. The key was looked for
# anywhere in the line and the value cut at the next "=": a game named
# "Space launch" put four lines in the Recents entry (no longer JSON), and
# "E=mc2" became "E", an entry for no file.
get_info_value() {
    printf '%s\n' "$1" | sed -n "s/^$2=//p" | head -n 1
}

# For a JSON string: a " or \ in a name (from miyoogamelist.xml) left the
# Recents line broken.
json_escape() {
    printf '%s' "$1" | sed 's/[\\"]/\\&/g'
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

j_label=$(json_escape "$label")
j_rompath=$(json_escape "$rompath")
j_imgpath=$(json_escape "$imgpath")
j_launch=$(json_escape "$launchpath")
if [ -e "$imgpath" ]; then
    recentFileLine="{\"label\":\"$j_label\",\"rompath\":\"$j_rompath\",\"imgpath\":\"$j_imgpath\",\"launch\":\"$j_launch\",\"type\":5}"
else
    recentFileLine="{\"label\":\"$j_label\",\"rompath\":\"$j_rompath\",\"launch\":\"$j_launch\",\"type\":5}"
fi

# A new card or profile has no recent list yet: cat failed, the script ended
# with an error and the game it showed was never started.
[ -f "$currentrecentlist" ] || : > "$currentrecentlist"
# printf, not echo: an echo that reads backslashes (dash, a host's sh) turned
# the escaped \\ of a name back into \ and broke the JSON (Guilhermecmt, #360)
printf '%s\n' "$recentFileLine" | cat - "$currentrecentlist" > $recentlist_temp && mv $recentlist_temp "$currentrecentlist"

# The game was chosen (cmd_to_run.sh is written): a list that could not be
# updated must not cancel it.
exit 0
