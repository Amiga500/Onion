#!/bin/sh
# Change between the main profile and the Guest (Guest Mode).
#
#   profile_switch.sh to Main|Guest   change profile; prints "PERCENT step"
#   profile_switch.sh repair          finish a change that was cut short
#   profile_switch.sh new             a new, empty Guest (Main playing)
#
# Exit: 0 done (or nothing to do), 1 no such profile, 2 not done and nothing
# changed (card full?), 3 done, but some lists could not be put back.
#
# On the card: Saves/CurrentProfile is who plays. Saves/MainProfile is there
# only while the Guest plays, Saves/GuestProfile only while the main profile
# does (Kids Mode, Backup, Tweaks and the installer read them like this).
#
# The console can go off at any point. What the change needs is saved first;
# then Saves/.profileSwitch says where it is going, and stays until the end:
# runtime.sh finds it at the next start and has the rest done, before
# anything can make a new, empty CurrentProfile. Without it, a cut between
# the two moves left no current profile, and the next change put the other
# profile aside as a leftover.

SD=${SDCARD_ROOT:-/mnt/SDCARD}
saves=$SD/Saves
cur=$saves/CurrentProfile
mark=$saves/.profileSwitch
sysjson=$SD/system.json
room=$sysjson.room # its place on a full card, see change()
sysdir=$SD/.tmp_update
app=$SD/App/Guest_Mode
rtc=${RTC_FLAG:-/tmp/rtc_available}
trap "" PIPE # goes on also if the page that shows it is gone
default_theme="/mnt/SDCARD/Themes/Silky RedOnion/"

names() { # target: where it comes from, where the one left goes
    case "$1" in
        Main) in=$saves/MainProfile park=$saves/GuestProfile config=configOFF.json ;;
        Guest) in=$saves/GuestProfile park=$saves/MainProfile config=configON.json ;;
        *) return 1 ;;
    esac
}

who() {
    [ -d "$saves/MainProfile" ] && echo Guest || echo Main
}

aside() { # folder: kept under another name, never deleted
    _to=$1-unused-$(date +%Y%m%d-%H%M%S)
    while [ -e "$_to" ]; do _to=${_to}x; done
    mv "$1" "$_to"
}

put() { # from, to: whole or not at all
    if cp "$1" "$2.tmp" && [ "$(wc -c < "$1")" -eq "$(wc -c < "$2.tmp")" ] && mv -f "$2.tmp" "$2"; then
        return 0
    fi
    rm -f "$2.tmp"
    return 1
}

save_lists() {
    mkdir -p "$cur/lists" || return 1
    for _f in "$SD"/Roms/*.json; do
        [ -f "$_f" ] || continue
        put "$_f" "$cur/lists/${_f##*/}" || return 1
    done
    # "Show recents" changed since the last time: the same list, with its
    # other name. Both put back, the recent games would be there twice.
    set -- recentlist.json recentlist-hidden.json
    [ -f "$SD/Roms/$1" ] || set -- "$2" "$1"
    [ ! -f "$SD/Roms/$1" ] || [ -f "$SD/Roms/$2" ] || rm -f "$cur/lists/$2"
}

save_theme() {
    mkdir -p "$cur/theme"
    if jq -r '.theme // empty' "$sysjson" > "$cur/theme/currentTheme.tmp" 2> /dev/null &&
        [ -s "$cur/theme/currentTheme.tmp" ]; then
        mv -f "$cur/theme/currentTheme.tmp" "$cur/theme/currentTheme"
    fi
    rm -f "$cur/theme/currentTheme.tmp"
}

load_lists() {
    _ok=0
    rm -f "$SD"/Roms/*.json "$SD"/Roms/*.json.tmp
    for _f in "$cur"/lists/*.json; do
        [ -f "$_f" ] || continue
        put "$_f" "$SD/Roms/${_f##*/}" || _ok=1
    done
    return $_ok
}

load_theme() {
    _theme=
    [ -f "$cur/theme/currentTheme" ] && IFS= read -r _theme < "$cur/theme/currentTheme"
    # None yet (a new Guest), or a theme no longer on the card
    if [ -z "$_theme" ] || { [ "$_theme" != ./ ] && [ ! -d "$SD${_theme#/mnt/SDCARD}" ]; }; then
        _theme=$default_theme
    fi
    rm -f "$room"
    jq --arg theme "$_theme" '.theme = $theme' "$sysjson" > "$sysjson.tmp" 2> /dev/null &&
        [ -s "$sysjson.tmp" ] && mv -f "$sysjson.tmp" "$sysjson"
    rm -f "$sysjson.tmp"
}

# From wherever it stopped to the end. Every step can be done twice.
finish() { # target
    names "$1" || {
        rm -f "$mark"
        return 1
    }
    if [ -d "$in" ]; then
        echo "40 Saves"
        if [ -d "$cur" ]; then
            if [ -e "$park" ]; then
                # Between the two moves, and something has made it again since
                aside "$cur" || return 2
            elif ! mv "$cur" "$park"; then
                rm -f "$mark"
                return 2
            fi
        fi
        if ! mv "$in" "$cur"; then
            [ ! -e "$cur" ] && [ -d "$park" ] && mv "$park" "$cur"
            rm -f "$mark"
            return 2
        fi
        sync
    elif [ ! -d "$cur" ] || [ ! -d "$park" ]; then
        rm -f "$mark" # not left by a change
        return 1
    fi
    echo "60 Favorites and recent games"
    load_lists
    _lists=$?
    echo "75 Theme"
    load_theme
    [ -f "$app/data/$config" ] && put "$app/data/$config" "$app/config.json"
    sync
    themeSwitcher --reapply_icons > /dev/null 2>&1
    rm -f "$mark"
    sync
    # A full card: the lists that could not be copied are moved. Only now: a
    # change done again from the start takes the ones in Roms away.
    if [ $_lists -ne 0 ]; then
        _lists=0
        for _f in "$cur"/lists/*.json; do
            [ ! -f "$_f" ] || [ -f "$SD/Roms/${_f##*/}" ] || mv "$_f" "$SD/Roms/${_f##*/}" || _lists=1
        done
        sync
    fi
    echo "100 Done"
    [ $_lists -eq 0 ] || return 3
}

repair() {
    [ ! -e "$room" ] || [ -f "$mark" ] || rm -f "$room"
    if [ -f "$mark" ]; then
        _target=
        IFS= read -r _target < "$mark"
        finish "$_target"
    elif [ ! -d "$cur" ] && [ -d "$saves/MainProfile" ]; then
        # Cut short before there was a mark (4.6.2 and earlier): Main back
        finish Main
    elif [ -d "$saves/GuestProfile.new" ] && [ ! -d "$saves/GuestProfile" ] && [ "$(who)" = Main ]; then
        # A new Guest, cut short with the old one just put aside
        mv "$saves/GuestProfile.new" "$saves/GuestProfile"
    fi
}

change() { # target
    repair
    names "$1" || return 1
    [ "$(who)" != "$1" ] || return 0
    [ -d "$in" ] && [ -d "$cur" ] || return 1
    # Without a clock of its own the console goes on from the time saved in
    # the profile
    [ -f "$rtc" ] || (cd "$app" && ./saveTime.sh) > /dev/null 2>&1
    echo "10 Favorites and theme"
    save_lists || return 2
    save_theme
    if [ "$1" = Guest ] && [ -f "$sysdir/config/.guestFollowsMain" ]; then
        echo "20 Settings of the games"
        # A copy that fails leaves the Guest's as they were
        sh "$sysdir/script/guest_copy_settings.sh" > /dev/null 2>&1
    fi
    # Left by an update made with the Guest playing: the default settings
    if [ -e "$park" ]; then
        aside "$park" || return 2
    fi
    # system.json is written again with the other theme, near the end. On a full
    # card that failed without a word, and the next change saved the theme left
    # there as this profile's own (Guigacmt): its place is taken now, or
    # nothing changes.
    if [ -f "$sysjson" ] && ! put "$sysjson" "$room"; then
        return 2
    fi
    sync
    if ! echo "$1" > "$mark.tmp" || [ ! -s "$mark.tmp" ] || ! mv -f "$mark.tmp" "$mark"; then
        rm -f "$mark.tmp" "$room"
        return 2
    fi
    sync
    finish "$1"
    _status=$?
    # A new Guest has no time saved yet: the clock stays as it is
    [ -f "$rtc" ] || [ ! -s "$cur/saves/currentTime.txt" ] || (cd "$app" && ./loadTime.sh) > /dev/null 2>&1
    return $_status
}

new_guest() {
    repair
    [ "$(who)" = Main ] || return 1
    # Named .new only when it is whole: repair puts that one in place
    _part=$saves/GuestProfile.part
    rm -rf "$saves/GuestProfile.new" "$_part"
    mkdir "$_part" || return 2
    for _d in config lists romScreens saves states theme; do
        mkdir "$_part/$_d" || return 2
    done
    # The settings the games start with: the main profile's
    if [ -d "$cur/config" ] && ! cp -r "$cur/config/." "$_part/config"; then
        rm -rf "$_part"
        return 2
    fi
    sync
    mv "$_part" "$saves/GuestProfile.new" || return 2
    if [ -d "$saves/GuestProfile" ]; then
        aside "$saves/GuestProfile" || return 2
    fi
    mv "$saves/GuestProfile.new" "$saves/GuestProfile" || return 2
    sync
}

case "$1" in
    to) change "$2" ;;
    repair) repair ;;
    new) new_guest ;;
    *) exit 1 ;;
esac
