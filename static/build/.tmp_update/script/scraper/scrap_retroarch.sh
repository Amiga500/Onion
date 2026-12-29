#!/bin/sh
#echo $0 $*    # for debugging

if [ -z "$1" ]
then
  echo -e "\nusage : scrap_retroarch.sh emu_folder_name [rom_name]\nexample : scrap_retroarch SFC\n"
  exit
fi

sysdir=/mnt/SDCARD/.tmp_update
. "$sysdir/script/scraper/rom_folders.sh"
PATH="$sysdir/bin:$PATH"
LD_LIBRARY_PATH="/mnt/SDCARD/.tmp_update/lib:$sysdir/lib/parasyte:$LD_LIBRARY_PATH"

echo performance > /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor
#$sysdir/bin/freemma > /dev/null

NONE='\033[00m'
RED='\033[01;31m'
GREEN='\033[01;32m'
YELLOW='\033[01;33m'
PURPLE='\033[01;35m'
CYAN='\033[01;36m'
WHITE='\033[01;37m'
BOLD='\033[1m'
UNDERLINE='\033[4m'
BLINK='\x1b[5m'

romcount=0
Scrap_Success=0
Scrap_Fail=0
Scrap_notrequired=0

CurrentSystem=$1
CurrentRom="$2"


get_ra_alias(){
	# find the corresponding remoteSystem for Retroarch scraping
case $1 in
	ATARI)               remoteSystem="Atari - 2600" ;;
	FIFTYTWOHUNDRED)     remoteSystem="Atari - 5200" ;;
	SEVENTYEIGHTHUNDRED) remoteSystem="Atari - 7800" ;;
	LYNX)                remoteSystem="Atari - Lynx" ;;
	# doom)              remoteSystem="DOOM" ;;
	DOS)                 remoteSystem="DOS" ;;
	FBNEO)               remoteSystem="FBNeo - Arcade Games" ;;
	PCE)                 remoteSystem="NEC - PC Engine - TurboGrafx 16" ;;
	PCECD)               remoteSystem="NEC - PC Engine CD - TurboGrafx-CD" ;;
	GB)                  remoteSystem="Nintendo - Game Boy" ;;
	GBA)                 remoteSystem="Nintendo - Game Boy Advance" ;;
	# gbc)               remoteSystem="Nintendo - Game Boy Color" ;;
	GBC)                 remoteSystem="Nintendo - Game Boy Color" ;;
	# 3ds)               remoteSystem="Nintendo - Nintendo 3DS" ;;
	# n64)               remoteSystem="Nintendo - Nintendo 64" ;;
	NDS)                 remoteSystem="Nintendo - Nintendo DS" ;;
	FC)                  remoteSystem="Nintendo - Nintendo Entertainment System" ;;
	POKE)                remoteSystem="Nintendo - Pokemon Mini" ;;
	SFC)                 remoteSystem="Nintendo - Super Nintendo Entertainment System" ;;
	# wii)               remoteSystem="Nintendo - Wii" ;;
	NEOGEO)              remoteSystem="SNK - Neo Geo" ;;
	NEOCD)               remoteSystem="SNK - Neo Geo CD" ;;
	NGP)                 remoteSystem="SNK - Neo Geo Pocket" ;;
	NGP)                 remoteSystem="SNK - Neo Geo Pocket Color" ;;
	SCUMMVM)             remoteSystem="ScummVM" ;;
	THIRTYTWOX)          remoteSystem="Sega - 32X" ;;
	VMU)                 remoteSystem="Sega - Dreamcast" ;;
	GG)                  remoteSystem="Sega - Game Gear" ;;
	MS)                  remoteSystem="Sega - Master System - Mark III" ;;
	MD)                  remoteSystem="Sega - Mega Drive - Genesis" ;;
	# genesiswide)       remoteSystem="Sega - Mega Drive - Genesis" ;;
	SEGACD)              remoteSystem="Sega - Mega-CD - Sega CD" ;;
	SATURN)              remoteSystem="Sega - Saturn" ;;
	PS)                  remoteSystem="Sony - PlayStation" ;;
	# ps2)               remoteSystem="Sony - PlayStation 2" ;;
	# psp)               remoteSystem="Sony - PlayStation Portable" ;;
	PANASONIC)           remoteSystem="The 3DO Company - 3DO" ;;
	CPC)                 remoteSystem="Amstrad - CPC" ;;
	ATARIST)             remoteSystem="Atari - ST" ;;
	COLECO)              remoteSystem="Coleco - ColecoVision" ;;
	INTELLIVISION)       remoteSystem="Mattel - Intellivision" ;;
	LUTRO)               remoteSystem="Lutro" ;;
	MSX)                 remoteSystem="Microsoft - MSX" ;;
	TIC)                 remoteSystem="TIC-80" ;;
	VECTREX)             remoteSystem="GCE - Vectrex" ;;
	ZXS)                 remoteSystem="Sinclair - ZX Spectrum" ;;
	*)
		echo "unknown system, exiting."
		exit
		;;
esac

}



#Retroarch system folder name
get_ra_alias $CurrentSystem
 #ls /mnt/SDCARD/Roms/$CurrentSystem
mkdir -p /mnt/SDCARD/Roms/$CurrentSystem/Imgs &> /dev/null
clear
printf '\033[31;1m'
echo -e "\n*****************************************************"
echo -e "*******************   RETROARCH   *******************"
echo -e "*****************************************************\n\n"
printf '\033[0m'
# "Scrape all favorites" (menu.sh): which game of how many
[ -n "$SCRAPER_PROGRESS" ] && echo -e "$SCRAPER_PROGRESS\n"

ScraperConfigFile=/mnt/SDCARD/.tmp_update/config/scraper.json
config=$(cat $ScraperConfigFile)
MediaType=$(echo "$config" | jq -r '.RetroarchMediaType')
if [ -z "$MediaType" ]; then
	ssMediaType=$(echo "$config" | jq -r '.ScreenscraperMediaType')
    echo -e " The currently selected media ($ssMediaType)\n is not compatible with the RetroArch scraper.\n\n\n\n\n\n\n\n\n\n\n\n Exiting."
	sleep 5
	exit
fi
echo "Media Type: $MediaType"
echo -e "Scraping $CurrentSystem...\n"
			
			
# =================
#this is a trick to manage spaces from find command, do not indent or modify
IFS='
'
set -f
# =================


#Roms loop
# New UI (progressUI, PROGRESS_UI set by the scraper's menu): how many games
# there are, on stderr so it reaches the progress screen (2>&1) and not the
# loop's list; the loop says which one it is on with "@@item".
progress_total() {
    _pt=$(cat)
    [ -n "$PROGRESS_UI" ] && printf '@@total %s\n' "$(printf '%s\n' "$_pt" | grep -c .)" >&2
    printf '%s\n' "$_pt"
}

# One game (CurrentRom: a game's menu, each favorite): its file at once when
# it is in the console folder. Looking through the whole folder (find) took
# seconds for every favorite (machiavallian); in a subfolder, as before.
rom_files() {
    if [ -n "$CurrentRom" ] && [ -f "/mnt/SDCARD/Roms/$CurrentSystem/$CurrentRom" ]; then
        echo "/mnt/SDCARD/Roms/$CurrentSystem/$CurrentRom"
        return
    fi
    find "/mnt/SDCARD/Roms/$CurrentSystem" -maxdepth 2 -type f \
	! -name '.*' ! -name '*.xml' ! -name '*.miyoocmd' ! -name '*.cfg' ! -name '*.db' \
	! -path '*/Imgs/*' ! -path '*/.*/*' -name "*$(name_pattern "$CurrentRom")*"
}

# The name of a game's picture on the server, for an address. It has "_" where
# the game has a character some file system refuses: "Q & A" was never found
# (Guigacmt).
thumbnail_name() { # ROM's name without extension
    printf '%s\n' "$1" | sed -e 's/[&`*/:<>?\\|"]/_/g' -e 's/%/%25/g' -e 's/#/%23/g' -e 's/ /%20/g'
}

for file in $(rom_files | progress_total); do
	
    echo "-------------------------------------------------"
    let romcount++;
    
    # Cleaning up names
    romName=$(basename "$file")
    romNameNoExtension=${romName%.*}	
    
    echo $romNameNoExtension
    [ -n "$PROGRESS_UI" ] && echo "@@item $romcount $romNameNoExtension"
    
    remoteSystemNoSpace=$(echo $remoteSystem | sed 's/ /%20/g')
    
    startcapture=true
     
    
    if [ $startcapture == true ]; then
    		
    	FILE=/mnt/SDCARD/Roms/$CurrentSystem/Imgs/$romNameNoExtension.png
    	if [ -f "$FILE" ]; then
    		echo -e "${YELLOW}already Scraped !${NONE}"
    		let Scrap_notrequired++;
    	else
            # Written elsewhere, then renamed: a picture cut short (connection
            # lost, full card, MENU) was kept as the game's and skipped as
            # "already Scraped" from then on (Guigacmt). Scaled in software, as
            # in the LaunchBox scraper.
            img="${FILE%.png}"
            wget -q -O "$img.dl.png" "http://thumbnails.libretro.com/$remoteSystemNoSpace/${MediaType}/$(thumbnail_name "$romNameNoExtension").png"
            WgetResult=$?
            if [ $WgetResult = 0 ] && [ -s "$img.dl.png" ] &&
                PNGSCALE_SOFTWARE=1 pngScale "$img.dl.png" "$img.tmp.png" && [ -s "$img.tmp.png" ] &&
                mv -f "$img.tmp.png" "$FILE"; then
                echo -e "${GREEN}Scraped!${NONE}"
                let Scrap_Success++;
            else
                # 8: the server answered that it has none
                case $WgetResult in
                    8) echo -e "${RED}No match found${NONE}" ;;
                    0) echo -e "${RED}Picture could not be converted.${NONE}" ;;
                    *) echo -e "${RED}Download failed.${NONE}" ;;
                esac
                let Scrap_Fail++;
            fi
            rm -f "$img.dl.png" "$img.tmp.png"
    	fi
    
    
    fi
done

echo -e "\n--------------------------"
echo "Total scanned roms   : $romcount"
echo "--------------------------"
echo "Successfully scraped: $Scrap_Success"
echo "Alread present       : $Scrap_notrequired"
echo "Failed or not found  : $Scrap_Fail"
echo -e "--------------------------\n"
# A moment to read the summary in the terminal; the new UI (SCRAPER_NATIVE)
# shows it on its own screen. Scrape favorites runs this for every game:
# 46 s of waiting for 23 games (machiavallian).
[ -n "$SCRAPER_NATIVE" ] || sleep 2
echo "**********   RetroArch scraping finished   **********"

echo ondemand > /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor

