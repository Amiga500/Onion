# Easy Netplay: what the other console can reach. Sourced by the five scripts
# of a session and by Netplay.sh.
#
# The FTP server of a session has no login, and served the whole card (for a
# trade with writing allowed) to whoever was on the same network. It serves
# this folder now: the files of the session, shown at the paths they have on
# the card and read-only, and one folder to write in (tmp). The paths are those
# the older versions ask for and send to: they play with this one as before.
#
# Only files are mounted here, never a folder: removing it cannot reach the card.

np_share=/tmp/netplay_share
np_list=/tmp/netplay_share.list # the files mounted, one a line
np_in=$np_share/tmp             # what the other console sends

# Everything back as it was. Twice, or with nothing there, does no harm.
share_stop() {
	killall -9 tcpsvd ftpd > /dev/null 2>&1
	if [ -f "$np_list" ]; then
		while IFS= read -r _sh_file; do
			umount "$_sh_file" 2> /dev/null || umount -l "$_sh_file" 2> /dev/null
		done < "$np_list"
		rm -f "$np_list"
	fi
	rm -rf "$np_share" 2> /dev/null
}

share_prepare() {
	share_stop
	mkdir -p "$np_in"
}

# A file of the card, read-only, at its own path. One that is not there (a
# game without a picture) is not there for the other console either.
share_file() { # file
	[ -f "$1" ] || return 1
	_sh_path=$1
	# Open MainUI's lists spell a game /mnt/SDCARD/Emu/<console>/../../Roms/...
	# and the older versions ask for it so: the folder it goes through
	case "$_sh_path" in
	/mnt/SDCARD/Emu/*/../../Roms/*)
		_sh_emu=${_sh_path#/mnt/SDCARD/Emu/}
		mkdir -p "$np_share/mnt/SDCARD/Emu/${_sh_emu%%/*}"
		_sh_path=/mnt/SDCARD/Roms/${_sh_path#*/../../Roms/}
		;;
	esac
	case "$_sh_path/" in
	*/../*) return 1 ;;
	/*) ;;
	*) return 1 ;;
	esac
	_sh_to=$np_share$_sh_path
	[ -e "$_sh_to" ] && return 0
	mkdir -p "${_sh_to%/*}" && : > "$_sh_to" || return 1
	echo "$_sh_to" >> "$np_list"
	mount -o bind "$1" "$_sh_to" && mount -o remount,bind,ro "$1" "$_sh_to" && return 0
	# Never one that could be written to
	umount "$_sh_to" 2> /dev/null
	rm -f "$_sh_to"
	log "Not shared: $_sh_path"
	return 1
}

# The cookie, the core, the game and its picture (as the other side looks for it)
share_session() { # core (or nothing), game
	share_file /mnt/SDCARD/RetroArch/retroarch.cookie
	[ -z "$1" ] || share_file "$1"
	share_file "$2"
	_sh_name=${2##*/}
	_sh_dir=${2#*/Roms/}
	share_file "/mnt/SDCARD/Roms/${_sh_dir%%/*}/Imgs/${_sh_name%.*}.png"
}

# BusyBox's ftpd: curl gets full paths from it (bftpd gives errors). It cannot
# leave the folder it is given (chroot).
share_serve() { # -w: the other console sends files too
	killall -9 bftpd tcpsvd > /dev/null 2>&1
	log "Starting FTP server"
	tcpsvd -E "${np_address:-0.0.0.0}" 21 ftpd $1 "$np_share" &
}
