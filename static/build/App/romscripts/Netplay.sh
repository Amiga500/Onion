#!/bin/sh
# echo $0 $*

scriptlabel="DynamicLabel"
scriptinfo="Launches the Netplay menu\nfor the selected ROM."
sysdir=/mnt/SDCARD/.tmp_update
require_networking=1

# DynamicLabel management:
if [ "$3" = "DynamicLabel" ]; then
	emulabel="$4"
	retroarch_core="$5"
	romdirname="$6"
	romext="$7"
	if [ -z "$romdirname" ] || [ "$romext" == "miyoocmd" ]; then
		DynamicLabel="none"
	else
		netplaycore_info=$(grep "^${romdirname};" "$sysdir/config/netplay_cores.conf")
		if [ -n "$netplaycore_info" ]; then
			netplaycore=${netplaycore_info#*;}
			netplaycore=${netplaycore%%;*}
			if [ "$netplaycore" = "none" ]; then
				DynamicLabel="No Netplay for $emulabel"
			else
				netplaycore_without_suffix=${netplaycore%%_libretro.so*}
				DynamicLabel="Netplay (core supported: ${netplaycore_without_suffix})"
			fi

		else
			DynamicLabel="Netplay (core not verified: ${retroarch_core%_libretro})"
		fi
	fi

	echo -n "$DynamicLabel" > /tmp/DynamicLabel.tmp
	exit
fi

echo performance > /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor

# The menu runs on ondemand (as runtime.sh sets it after a game). The netplay
# scripts start RetroArch themselves, so nothing else puts it back: every way
# out of this script goes through here. A game menu script exits non-zero to
# go back to the list: a bare exit (0) started the game after B or a session.
netplay_end() {
	echo ondemand > /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor
	exit 1
}

cores_configurator() {

	if [ "$romdirname" == "GB" ] || [ "$romdirname" == "GBC" ]; then
		tgb_dual_opts="/mnt/SDCARD/Saves/CurrentProfile/config/TGB Dual/TGB Dual.opt"
		tgb_dual_opts_tmp="/tmp/TGB Dual.patch"
		echo -e "tgbdual_single_screen_mp = \"player ${PlayerNum} only\"" > "$tgb_dual_opts_tmp"
		echo -e "tgbdual_audio_output = \"Game Boy #${PlayerNum}\"" >> "$tgb_dual_opts_tmp"
		$sysdir/script/patch_ra_cfg.sh "$tgb_dual_opts_tmp" "$tgb_dual_opts"
		rm "$tgb_dual_opts_tmp"
	fi

	if [ "$romdirname" == "MD" ]; then
		pico_opts_tmp="/tmp/MD.patch"
		echo -e "picodrive_input1 = \"6 button pad\"" > "$pico_opts_tmp"
		echo -e "picodrive_input2 = \"6 button pad\"" >> "$pico_opts_tmp"
		$sysdir/script/patch_ra_cfg.sh "$pico_opts_tmp" "/mnt/SDCARD/Saves/CurrentProfile/config/PicoDrive/PicoDrive.opt"
		rm "$pico_opts_tmp"
	fi
}

romdirname=$(echo "$1" | grep -o '/Roms/[^/]*' | cut -d'/' -f3)
if [ "$romdirname" == "GB" ] || [ "$romdirname" == "GBC" ]; then
	EasyNetplayPokemon="Easy Netplay - Pokemon Trade/Battle GB/GBC"
	EasyNetplayPokemonScriptHost="$sysdir/script/netplay/easy-netplay_server_pokemon.sh"
	EasyNetplayPokemonScriptClient="$sysdir/script/netplay/easy-netplay_client_pokemon.sh"
fi
if [ "$romdirname" == "GBA" ]; then
	EasyNetplayPokemon="Easy Netplay - Pokemon Trade/Battle GBA"
	EasyNetplayPokemonScriptHost="$sysdir/script/netplay/easy-netplay_server_pokemon_GBA.sh"
	EasyNetplayPokemonScriptClient="$sysdir/script/netplay/easy-netplay_client_pokemon_GBA.sh"
fi
# Netplay mode main script:
cd $sysdir
echo "###################################################################################################################"
echo "#################################### Netplay.sh script start.######################################################"
echo "###################################################################################################################"
LD_PRELOAD=/mnt/SDCARD/miyoo/lib/libpadsp.so prompt -t "Netplay" \
	"Host a session..." \
	"Join a session..."

retcode=$?
if [ $retcode -eq 0 ]; then

	PlayerNum=1
	LD_PRELOAD=/mnt/SDCARD/miyoo/lib/libpadsp.so prompt -t "HOST - Netplay type" \
		"Standard Netplay (Use current Wifi)" \
		"Easy Netplay (play anywhere, local only)" \
		"$EasyNetplayPokemon"

	retcode=$?

	[ "$retcode" -ne 255 ] && cores_configurator

	if [ $retcode -eq 0 ]; then
		/bin/sh "$sysdir/script/netplay/standard-netplay.sh" "$1" "$2" "host"
	elif [ $retcode -eq 1 ]; then
		easy_host=1
		/bin/sh "$sysdir/script/netplay/easy-netplay_server.sh"
	elif [ $retcode -eq 2 ]; then
		easy_host=1
		/bin/sh "$EasyNetplayPokemonScriptHost" "$1"
	elif [ $retcode -eq 255 ]; then
		netplay_end
	fi
elif [ $retcode -eq 1 ]; then
	PlayerNum=2
	LD_PRELOAD=/mnt/SDCARD/miyoo/lib/libpadsp.so prompt -t "JOIN - Netplay type" \
		"Standard Netplay (Use current Wifi)" \
		"Easy Netplay (play anywhere, local only)" \
		"$EasyNetplayPokemon"

	retcode=$?
	[ "$retcode" -ne 255 ] && cores_configurator
	if [ $retcode -eq 0 ]; then
		/bin/sh "$sysdir/script/netplay/standard-netplay.sh" "$1" "$2" "join"
	elif [ $retcode -eq 1 ]; then
		/bin/sh "$sysdir/script/netplay/easy-netplay_client.sh"
	elif [ $retcode -eq 2 ]; then
		/bin/sh "$EasyNetplayPokemonScriptClient" "$1"
	elif [ $retcode -eq 255 ]; then
		netplay_end
	fi

elif [ $retcode -eq 255 ]; then
	netplay_end
fi

if [ "$romdirname" == "GB" ] || [ "$romdirname" == "GBC" ]; then
	echo -e "tgbdual_single_screen_mp = \"player 1 only\"" > "$tgb_dual_opts_tmp"
	echo -e "tgbdual_audio_output = \"Game Boy #1\"" >> "$tgb_dual_opts_tmp"
	$sysdir/script/patch_ra_cfg.sh "$tgb_dual_opts_tmp" "$tgb_dual_opts"
	rm "$tgb_dual_opts_tmp"
fi

echo "###################################################################################################################"
echo "############################################# Netplay.sh script end. ##############################################"
echo "###################################################################################################################"

# MENU while a session is set up kills the netplay script with SIGKILL
# (pressMenu2Kill): its own cleanup never runs. What it left goes here.
# Joining side: /tmp/old_ipv4.txt. Host side: its hotspot (hotspot_create.sh
# stopped any other hostapd first).
if [ -f "/tmp/old_ipv4.txt" ] || { [ "$easy_host" = 1 ] && pgrep hostapd > /dev/null; }; then
	"$sysdir/script/network/hotspot_cleanup.sh"
	touch /tmp/network_changed # the user's own services come back with the next network check
fi
# The session's FTP server must never outlive it, nor the files it shows
# (mounted from the card). Only netplay starts tcpsvd; the user's FTP is bftpd.
if pgrep tcpsvd > /dev/null || [ -d /tmp/netplay_share ]; then
	killall -9 tcpsvd
	[ -f "$sysdir/script/netplay/netplay_share.sh" ] &&
		. "$sysdir/script/netplay/netplay_share.sh" && share_stop
	touch /tmp/network_changed
fi

# Off in the settings, Wi-Fi was turned on for the session: it stayed on. The
# network check, on the way back to the list, turns it off.
[ "$("$sysdir/bin/jsonval" wifi)" = 0 ] && touch /tmp/network_changed

# Back to power save as Wi-Fi normally runs (netplay turned it off): on,
# or off while a file-transfer service is on.
"$sysdir/script/network/wifi_power_save.sh" auto

netplay_end
