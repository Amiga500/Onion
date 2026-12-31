#!/bin/sh

# Prompts in the menus' style (shellect.sh): the button names (A, MENU,
# START: ...) in red, the rest as it is. One line of single-spaced words.
keys_red() { # text
    _kr_sep=
    # No globbing while splitting the words; the caller's setting after.
    case $- in *f*) _kr_glob= ;; *) _kr_glob=1 ;; esac
    set -f
    for _kr_w in $1; do
        printf '%s' "$_kr_sep"
        _kr_sep=' '
        _kr_key=${_kr_w%[,.]}
        case $_kr_key in
            A | A: | B | B: | X | X: | Y | Y: | MENU | MENU: | START | START: | SELECT | SELECT: | L1 | L1: | R1 | R1: | Enter | Enter:)
                printf '\033[31;1m%s\033[0m%s' "$_kr_key" "${_kr_w#"$_kr_key"}" ;;
            *) printf '%s' "$_kr_w" ;;
        esac
    done
    [ -n "$_kr_glob" ] && set +f
    return 0
}

# "Press A to ...": wait for A only. Any key used to go on, so a D-pad press
# (or the console resting on its buttons) skipped the message. A reaches the
# terminal as a space, START as Enter, the D-pad as Esc [ A..D: only the
# space ends the wait (or no input at all: the terminal is gone).
press_a() { # prompt
    keys_red "$1"
    while IFS= read -n 1 -s -r _pa_key; do
        [ "$_pa_key" = " " ] && break
    done
}
#echo $0 $*    # for debugging

if [ -z "$1" ]
then
  echo -e "\nusage : scrap_screenscraper.sh emu_folder_name [rom_name]\nexample : scrap_screenscraper.sh SFC\n"
  exit
fi

sysdir=/mnt/SDCARD/.tmp_update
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
GameInfo_Success=0
GameInfo_Fail=0

CurrentSystem=$1
CurrentRom="$2"


Screenscraper_information () {
clear 

cat << 	EOF

===================================
      = Screenscraper.fr =
===================================

Maximum number of requests per day:

-----------------------------------

Non-registered : 10.000 requests per day

level 0 to 19  : 20.000 requests per day
level 19 to 29 : 50.000 requests per day
level > 29     : 100.000 requests per day

1 or 2€  donation : 50.000  requests per day
5 or 10€ donation : 100.000 requests per day
moderator/Admin     : 200.000 requests per day

-----------------------------------





EOF

press_a "Press A to continue"
clear 

cat << 	EOF

===================================
      = Screenscraper.fr =
===================================

Additional information :

-----------------------------------

Increase your level requires to participate in the
evolution of the Screenscraper database and media. 

Quota counters are reset every day at midnight 
(French time - UTC+2) 

Download speed also increase with participation 
to database or with donations.

All is detailed at : 
https://www.screenscraper.fr/faq.php

-----------------------------------

EOF

press_a "Press A to continue"
clear
}



# A ROM too big for the second search, by checksum. Its size is the reason only
# when ScreenScraper answered that it does not know the name: with no answer it
# was not looked up at all, and the next time it may well be found.
ss_no_checksum() {
    if [ "$ss_nomatch" = 1 ]; then
        echo -e "${RED}Rom is too big to make a checksum.${NONE}"
    else
        echo -e "${RED}Game not looked up: try again later.${NONE}"
    fi
}

# Function to search on screenscraper with retry logic
search_on_screenscraper() {
    local retry_count=0
    local max_retries=5
    # ScreenScraper answered that it has no such game (not a failed request).
    ss_nomatch=0

    while true; do
		# TODO : managing multithread for users who have it.
        api_result=$(curl -k -s "$url")
		Head_api_result=$(echo "$api_result" | head -n 1)
        
        # Don't check art if max threads for leechers is used
        if echo "$Head_api_result" | grep -q "The maximum threads"; then
            if [ "$retry_count" -ge "$max_retries" ]; then
                echo "The Screenscraper API is too busy for non-users. Please try again later (or register)."
                echo "Press any key to finish"
                read dummy
                break
            else
                let retry_count++
                echo "Retrying API call ($retry_count / $max_retries)..."
				echo "Registering a Screenscraper account can help !"
                sleep_duration=$((5 + retry_count))
                sleep "$sleep_duration"
            fi
        else
            break  # we have a result, we exit 
        fi
    done

    # Don't check art if screenscraper is closed
    if echo "$Head_api_result" | grep -q "API closed"; then
        echo -e "${RED}The Screenscraper API is currently down, please try again later.${NONE}"
        let Scrap_Fail++
        press_a "Press A to exit"
        return
    fi

    # Don't check art after a failed curl request
    if [ -z "$Head_api_result" ]; then
        echo -e "${RED}Request failed${NONE}"
        echo "Request failed for $romNameNoExtensionTrimmed" >> /mnt/SDCARD/.tmp_update/logs/scrap.log
        let Scrap_Fail++
        return
    fi
    
    # Don't check art if screenscraper can't find a match
    if echo "$Head_api_result" | grep -q "^Erreur"; then
        # Only "... non trouvée !" means ScreenScraper has no such game; a
        # login error or a quota message starts with "Erreur" too.
        if ! echo "$Head_api_result" | grep -q "non trouv"; then
            echo -e "${RED}ScreenScraper refused the request${NONE}"
            echo "Request refused for $romNameNoExtensionTrimmed" >> /mnt/SDCARD/.tmp_update/logs/scrap.log
            return
        fi
        ss_nomatch=1
        echo -e "${RED}No match found${NONE}"
        echo "Couldn't find a match for $romNameNoExtensionTrimmed" >> /mnt/SDCARD/.tmp_update/logs/scrap.log
        return
    fi

    gameIDSS=$(echo "$api_result" | jq -r '.response.jeu.id')
	if ! [ "$gameIDSS" -eq "$gameIDSS" ] 2> /dev/null; then
		gameIDSS=$(echo "$api_result" | jq -r '.jeu.id')
	fi
}




get_ssSystemID() {
  case $1 in
    ADVMAME)            ssSystemID="75";;    # Mame
    AMIGA)              ssSystemID="64";;    # Commodore Amiga
    AMIGACD)            ssSystemID="134";;   # Commodore Amiga CD
    ARCADE)             ssSystemID="75";;    # Mame
    ARDUBOY)            ssSystemID="263";;   # Arduboy
    ATARI)              ssSystemID="26";;    # Atari 2600
    ATARIST)            ssSystemID="42";;    # Atari ST
    COLECO)             ssSystemID="183";;   # Coleco
    COMMODORE)          ssSystemID="66";;    # Commodore 64
    CPC)                ssSystemID="65";;    # Amstrad CPC
    CPS1)               ssSystemID="6";;     # Capcom Play System
    CPS2)               ssSystemID="7";;     # Capcom Play System 2
    CPS3)               ssSystemID="8";;     # Capcom Play System 3
    DAPHNE)             ssSystemID="49";;    # Daphne
    DOS)                ssSystemID="135";;   # DOS
    EASYRPG)            ssSystemID="231";;   # EasyRPG
    EBK)                ssSystemID="93";;    # EBK
    EIGHTHUNDRED)       ssSystemID="43";;    # Atari 800
    FAIRCHILD)          ssSystemID="80";;    # Fairchild Channel F
    FBA2012)            ssSystemID="75";;    # FBA2012
    FBALPHA)            ssSystemID="75";;    # FBAlpha
    FBNEO)              ssSystemID="";;      # FBNeo (Empty)
    FC)                 ssSystemID="3";;     # NES (Famicom)
    FDS)                ssSystemID="106";;   # Famicom Disk System
    FIFTYTWOHUNDRED)    ssSystemID="40";;    # Atari 5200
    GB)                 ssSystemID="9";;     # Game Boy
    GBA)                ssSystemID="12";;    # Game Boy Advance
    GBC)                ssSystemID="10";;    # Game Boy Color
    GG)                 ssSystemID="21";;    # Sega Game Gear
    GW)                 ssSystemID="52";;    # Nintendo Game & Watch
    INTELLIVISION)      ssSystemID="115";;   # Intellivision
    JAGUAR)             ssSystemID="27";;    # Atari Jaguar
    LUTRO)              ssSystemID="206";;   # Lutro
    LYNX)               ssSystemID="28";;    # Atari Lynx
    MAME2000)           ssSystemID="75";;    # Mame 2000
    MAME2003)           ssSystemID="75";;    # Mame 2003
    MBA)                ssSystemID="75";;    # MBA
    MD)                 ssSystemID="1";;     # Sega Genesis (Mega Drive)
    MDHACKS)            ssSystemID="1";;     # Sega Genesis (Mega Drive) Hacks
    MEGADUCK)           ssSystemID="90";;    # Megaduck
    MS)                 ssSystemID="2";;     # Sega Master System
    MSX)                ssSystemID="113";;   # MSX
    NDS)                ssSystemID="15";;    # NDS
    NEOCD)              ssSystemID="70";;    # Neo Geo CD
    NEOGEO)             ssSystemID="142";;   # Neo Geo AES
    NGP)                ssSystemID="25";;    # Neo Geo Pocket
    ODYSSEY)            ssSystemID="104";;   # Videopac / Magnavox Odyssey 2
    OPENBOR)            ssSystemID="214";;   # OpenBOR
    PALM)               ssSystemID="219";;   # Palm
    PANASONIC)          ssSystemID="29";;    # 3DO
    PCE)                ssSystemID="31";;    # NEC TurboGrafx-16 / PC Engine
    PCECD)              ssSystemID="114";;   # NEC TurboGrafx-CD
    PCEIGHTYEIGHT)      ssSystemID="221";;   # NEC PC-8000 & PC-8800 series / NEC PC-8801
    PCFX)               ssSystemID="72";;    # NEC PC-FX
    PCNINETYEIGHT)      ssSystemID="208";;   # NEC PC-98 / NEC PC-9801
    PICO)               ssSystemID="234";;   # PICO
    POKE)               ssSystemID="211";;   # Pokemon Mini
    PORTS)              ssSystemID="137";;   # PC Win9X
    PS)                 ssSystemID="57";;    # Sony Playstation
    SATELLAVIEW)        ssSystemID="107";;   # Satellaview
    SATURN)             ssSystemID="22";;    # Sega Saturn
    SCUMMVM)            ssSystemID="123";;   # ScummVM
    SEGACD)             ssSystemID="20";;    # Sega CD
    SEGASGONE)          ssSystemID="109";;   # Sega SG-1000
    SEVENTYEIGHTHUNDRED) ssSystemID="41";;    # Atari 7800
    SFC)                ssSystemID="4";;     # Super Nintendo (SNES)
    SGB)                ssSystemID="127";;   # Super Game Boy
    SGFX)               ssSystemID="105";;   # NEC PC Engine SuperGrafx
    SUFAMI)             ssSystemID="108";;   # Sufami Turbo
    SUPERVISION)        ssSystemID="207";;   # Supervision
    THIRTYTWOX)         ssSystemID="19";;    # Sega 32X
    THOMSON)            ssSystemID="141";;   # Thomson
    TIC)                ssSystemID="222";;   # TIC-80
    UZEBOX)             ssSystemID="216";;   # Uzebox
    VB)                 ssSystemID="11";;    # Virtual Boy
    VECTREX)            ssSystemID="102";;   # Vectrex
    VIC20)              ssSystemID="73";;    # Commodore VIC-20
    VIDEOPAC)           ssSystemID="104";;   # Videopac
    VMU)                ssSystemID="23";;    # Dreamcast VMU (useless)
    WS)                 ssSystemID="45";;    # Bandai WonderSwan & Color
    X68000)             ssSystemID="79";;    # Sharp X68000
    XONE)               ssSystemID="220";;   # Sharp X1
    ZXEIGHTYONE)        ssSystemID="77";;    # Sinclair ZX-81
    ZXS)                ssSystemID="76";;    # Sinclair ZX Spectrum
    *)                  echo "Unknown platform"
  esac
}






# ---- Game Info media (Open MainUI 1.1.0) ----
# Besides the cover (Imgs), ScreenScraper can fill what Game Info shows, in
# the console's ROM folder (gi_root, see gi_set_root), named like the ROM
# without its extension (gi_name):
#   desc        gamelist.xml: description, genre, rating, date, developer...
#   box2dfront  media/box2dfront/<name>.png  (front of the box, gallery)
#   box2dback   media/box2dback/<name>.png
#   box3d       media/box3d/<name>.png
#   screenshot  media/screenshot/<name>.png, title screen as <name>-1.png
#   video       media/videos/<name>.mp4      (several MB each)
#   manual      media/manuals/<name>.pdf     (often tens of MB)
# Which ones: "ScreenscraperGameInfo" in scraper.json, a comma list.
# What ScreenScraper doesn't have for a game is written down in
# media/.gameinfo_none ("<item> <ROM path>"), so that the next scraping
# doesn't ask again for every game without, say, a 3D box. Delete the file
# to ask again.
GI_DEFAULT="desc,box2dfront,box2dback,box3d,screenshot"
# Pictures are asked at the size of the largest screen (Mini v4, Flip).
GI_PICTURE_SIZE="maxwidth=752&maxheight=560"

# Is there already a gamelist.xml entry for this ROM, ours or another
# scraper's? Its <path> is "./<ROM>" or "<ROM>", with & < > escaped, and ' "
# raw (most scrapers), as &#39; &quot; (ours, jq's @html) or as &apos; &quot;.
# Without any of those characters in the name, a single grep and no jq: this
# runs for every ROM of the console.
gi_has_entry() {
    [ -f "$gi_root/gamelist.xml" ] || return 1
    case "$gi_rel" in
        *[\&\<\>\'\"]*)
            gi_min=$(printf '%s' "$gi_rel" | sed -e 's/&/\&amp;/g' -e 's/</\&lt;/g' -e 's/>/\&gt;/g')
            gi_html=$(printf '%s' "$gi_min" | sed -e "s/'/\&#39;/g" -e 's/"/\&quot;/g')
            gi_apos=$(printf '%s' "$gi_min" | sed -e "s/'/\&apos;/g" -e 's/"/\&quot;/g')
            grep -qF -e "<path>./$gi_min</path>" -e "<path>$gi_min</path>" \
                -e "<path>./$gi_html</path>" -e "<path>$gi_html</path>" \
                -e "<path>./$gi_apos</path>" -e "<path>$gi_apos</path>" \
                "$gi_root/gamelist.xml"
            ;;
        *)
            grep -qF -e "<path>./$gi_rel</path>" -e "<path>$gi_rel</path>" "$gi_root/gamelist.xml"
            ;;
    esac
}

gi_wanted() { # item
    case ",$GameInfoMedia," in
        *",$1,"*) return 0 ;;
    esac
    return 1
}

# Is $1 a whole line of file $2? (Not grep -xF: BusyBox 1.20.2 takes it as
# a substring search.)
gi_has_line() {
    while IFS= read -r _gl || [ -n "$_gl" ]; do
        [ "$_gl" = "$1" ] && return 0
    done < "$2"
    return 1
}

# Is $1 a whole line of the text $2? (A case pattern in quotes: the ROM's
# name is taken as it is, brackets too.)
gi_line_in() {
    case "
$2
" in
        *"
$1
"*) return 0 ;;
    esac
    return 1
}

# The wanted items this ROM is still missing, one per line. .gameinfo_none
# is read once for the ROM: read whole for each item, line by line by the
# shell, it slowed down every game of a big console (AyeChihuahua).
gi_missing() {
    gi_none_here=
    [ -f "$gi_root/media/.gameinfo_none" ] &&
        gi_none_here=$(grep -F -- " $gi_rel" "$gi_root/media/.gameinfo_none")
    for gi_item in desc box2dfront box2dback box3d screenshot video manual; do
        gi_wanted "$gi_item" || continue
        [ -n "$gi_none_here" ] &&
            gi_line_in "$gi_item $gi_rel" "$gi_none_here" && continue
        case "$gi_item" in
            desc)
                gi_has_entry && continue ;;
            box2dfront | box2dback | box3d | screenshot)
                [ -f "$gi_root/media/$gi_item/$gi_name.png" ] && continue ;;
            video)
                [ -f "$gi_root/media/videos/$gi_name.mp4" ] && continue ;;
            manual)
                [ -f "$gi_root/media/manuals/$gi_name.pdf" ] && continue ;;
        esac
        echo "$gi_item"
    done
}

# The URL of a ScreenScraper media type, in the region order (Region1..8),
# or nothing. $1: type, from the "medias" of the game ($gi_medias).
gi_media_url() {
    printf '%s\n' "$gi_medias" | jq -r --arg MediaType "$1" \
        --arg Region1 "$Region1" --arg Region2 "$Region2" --arg Region3 "$Region3" \
        --arg Region4 "$Region4" --arg Region5 "$Region5" --arg Region6 "$Region6" \
        --arg Region7 "$Region7" --arg Region8 "$Region8" \
        'if type == "array" then . else [] end |
         map(select(.type == $MediaType)) |
         sort_by(if .region == $Region1 then 0
               elif .region == $Region2 then 1
               elif .region == $Region3 then 2
               elif .region == $Region4 then 3
               elif .region == $Region5 then 4
               elif .region == $Region6 then 5
               elif .region == $Region7 then 6
               elif .region == $Region8 then 7
               else 8 end) |
         .[0].url // empty' 2> /dev/null | head -n 1
}

# The first bytes of a file, in hex.
gi_magic() { # file, bytes
    head -c "$2" "$1" 2> /dev/null | od -An -tx1 | tr -d ' \n'
}

# Downloads a URL to a file, kept only if it really is that kind of file
# (ScreenScraper answers some errors with a page of text). A JPEG picture is
# turned into the PNG Open MainUI needs. $1 url, $2 destination, $3 png|pdf|mp4
gi_fetch() {
    gi_part="$2.part"
    mkdir -p "$(dirname "$2")"
    rm -f "$gi_part"
    # A download wget reports as failed is not kept, even with the right first
    # bytes: cut short (connection lost, SD card full), it would stay broken,
    # as a file that is there is not fetched again.
    if ! wget -q --no-check-certificate -O "$gi_part" "$1" 2> /dev/null ||
        [ ! -s "$gi_part" ]; then
        rm -f "$gi_part"
        return 1
    fi
    gi_sig=$(gi_magic "$gi_part" 8)
    case "$3" in
        png)
            case "$gi_sig" in
                89504e47*) ;;
                ffd8ff*)
                    mv -f "$gi_part" "$gi_part.jpg"
                    jpg2png_stb "$gi_part.jpg" "$gi_part" 752 560 > /dev/null 2>&1
                    rm -f "$gi_part.jpg"
                    case "$(gi_magic "$gi_part" 4)" in
                        89504e47) ;;
                        *) rm -f "$gi_part"; return 1 ;;
                    esac ;;
                *) rm -f "$gi_part"; return 1 ;;
            esac ;;
        pdf)
            case "$gi_sig" in
                25504446*) ;;
                *) rm -f "$gi_part"; return 1 ;;
            esac ;;
        mp4)
            # ISO media: "ftyp" at the 5th byte.
            case "$gi_sig" in
                ????????66747970) ;;
                *) rm -f "$gi_part"; return 1 ;;
            esac ;;
    esac
    mv -f "$gi_part" "$2"
}

# A picture of a single colour: for boxes it has no scan of (mostly the
# back), ScreenScraper can send a whole green picture, a good PNG. Made 16 x 16
# such a picture is under 100 bytes, a real box from about 280 up (94 pictures
# measured on a Mini Plus). Only the small files are looked at, as it takes
# about half a second: a green one of 752 x 560 is under 120 KB. Under 60
# bytes it is no PNG: not known, kept.
gi_plain() { # picture
    [ "$(wc -c < "$1")" -lt 122880 ] || return 1
    gi_small=/tmp/gi_small.png
    rm -f "$gi_small"
    jpg2png_stb "$1" "$gi_small" 16 16 > /dev/null 2>&1
    gi_size=0
    [ -f "$gi_small" ] && gi_size=$(wc -c < "$gi_small")
    rm -f "$gi_small"
    [ "$gi_size" -ge 60 ] && [ "$gi_size" -lt 150 ]
}

# The <game> entry of gamelist.xml for this ROM, from the game's
# ScreenScraper record ($gi_game, .response.jeu): name, description, genre
# and the rest in English when there is, XML-escaped. Rating: ScreenScraper's
# note is out of 20, gamelist.xml's 0 to 1.
gi_entry() {
    printf '%s\n' "$gi_game" | jq -r --arg path "./$gi_rel" \
        --arg Region1 "$Region1" --arg Region2 "$Region2" --arg Region3 "$Region3" \
        '(.response.jeu // .jeu // {}) as $j |
         def lang(a): ((a // []) | (map(select(.langue == "en")) + .) | .[0].text) // "";
         def byregion(a): ((a // []) |
             (map(select(.region == $Region1)) + map(select(.region == $Region2)) +
              map(select(.region == $Region3)) + map(select(.region == "wor")) +
              map(select(.region == "ss")) + .) | .[0].text) // "";
         def tag(n; v): if (v | tostring | length) > 0
             then "    <\(n)>\(v | tostring | @html)</\(n)>\n" else "" end;
         (byregion($j.dates) | tostring) as $date |
         def digits: (explode | length > 0) and (explode | all(. >= 48 and . <= 57));
         (if ($date | length) >= 10 and ($date[4:5] == "-") and ($date[7:8] == "-")
             and ($date[0:4] | digits) and ($date[5:7] | digits) and ($date[8:10] | digits)
          then ($date[0:4] + $date[5:7] + $date[8:10] + "T000000")
          elif ($date | length) == 4 and ($date | digits) then ($date + "0101T000000")
          else "" end) as $released |
         ((($j.note.text // "") | tostring | tonumber? // null) as $n |
          if $n == null then "" else ($n * 5 | floor) / 100 end) as $rating |
         "  <game>\n" +
         tag("path"; $path) +
         tag("name"; byregion($j.noms)) +
         tag("desc"; lang($j.synopsis)) +
         tag("genre"; ([($j.genres // [])[] | lang(.noms)] | map(select(length > 0)) | join(", "))) +
         tag("rating"; $rating) +
         tag("releasedate"; $released) +
         tag("developer"; ($j.developpeur.text // "")) +
         tag("publisher"; ($j.editeur.text // "")) +
         tag("players"; ($j.joueurs.text // "")) +
         "  </game>"'
}

# The entries wait in gamelist.xml.entry and go into gamelist.xml
# GI_DESC_BATCH at a time, and at the end of the scraping: the whole list is
# written again each time, so one ROM at a time meant as many rewrites of a
# growing file as ROMs (hundreds of MB on the SD card for a big console).
# 1 (the default, and the tests) writes each entry at once; the scraping
# below sets it higher. Entries still waiting when the power is lost are
# asked again at the next scraping.
GI_DESC_BATCH=${GI_DESC_BATCH:-1}
gi_pending=0

# Adds this ROM's entry to the ones waiting for the console's gamelist.xml,
# and writes them when there are enough. A gamelist.xml without </gameList>
# is left alone.
gi_write_desc() {
    gi_list="$gi_root/gamelist.xml"
    # Power lost while the new list replaced the old one (a rename on FAT32
    # is not atomic): the whole new list is still in .tmp. Put it back
    # before a new empty list would be made over it.
    if [ ! -s "$gi_list" ] && [ -s "$gi_list.tmp" ] && grep -q '</gameList>' "$gi_list.tmp"; then
        mv -f "$gi_list.tmp" "$gi_list"
    fi
    if [ ! -s "$gi_list" ]; then
        printf '<?xml version="1.0"?>\n<gameList>\n</gameList>\n' > "$gi_list"
    fi
    grep -q '</gameList>' "$gi_list" || return 1
    # Nothing waiting: what an earlier scraping left there (cut short, maybe
    # in the middle of an entry) is not used.
    [ "$gi_pending" -gt 0 ] || rm -f "$gi_list.entry"
    gi_entry > "$gi_list.one" || { rm -f "$gi_list.one"; return 1; }
    grep -q '<path>' "$gi_list.one" || { rm -f "$gi_list.one"; return 1; }
    cat "$gi_list.one" >> "$gi_list.entry" || { rm -f "$gi_list.one"; return 1; }
    rm -f "$gi_list.one"
    gi_pending=$((gi_pending + 1))
    [ "$gi_pending" -lt "$GI_DESC_BATCH" ] && return 0
    gi_flush_desc
}

# Writes the waiting entries into gamelist.xml, before its last </gameList>.
# Nothing to do without any. When the list cannot be written whole the
# entries are dropped (their ROMs are asked again at the next scraping).
gi_flush_desc() {
    [ "${gi_pending:-0}" -gt 0 ] || return 0
    gi_list="$gi_root/gamelist.xml"
    gi_flushed=$gi_pending
    gi_pending=0
    awk -v entry="$gi_list.entry" '
        { line[NR] = $0 }
        /<\/gameList>/ { last = NR }
        END {
            for (i = 1; i <= NR; i++) {
                if (i != last) { print line[i]; continue }
                s = line[i]; pos = 0; rest = s
                while ((k = index(rest, "</gameList>")) > 0) { pos += k; rest = substr(rest, k + 1) }
                if (pos > 1) print substr(s, 1, pos - 1)
                while ((getline l < entry) > 0) print l
                print substr(s, pos)
            }
        }' "$gi_list" > "$gi_list.tmp" &&
        # Only a whole new list replaces the old one: written short (SD card
        # full), it would lose every entry after the cut, other scrapers' too.
        grep -q '</gameList>' "$gi_list.tmp" && mv -f "$gi_list.tmp" "$gi_list"
    gi_ok=$?
    rm -f "$gi_list.entry" "$gi_list.tmp"
    if [ $gi_ok -ne 0 ] && [ "$gi_flushed" -gt 1 ]; then
        echo -e "${RED}gamelist.xml could not be written: $gi_flushed descriptions not saved${NONE}"
    fi
    return $gi_ok
}

# Where Game Info looks for this ROM's media and gamelist.xml: the console's
# ROM folder, Roms/SCUMMVM/Shortcuts for ScummVM ($gi_subfolders, from
# rom_folders.sh). They were always written in Roms/<console> and never shown
# for ScummVM and Ports (zazzagone). $1: ROM file
gi_set_root() {
    gi_new=$gi_console
    while IFS= read -r gi_sub; do
        case "$gi_sub" in '') continue ;; esac
        case "$1" in
            "$gi_console/$gi_sub"/*) gi_new=$gi_console/$gi_sub; break ;;
        esac
    done <<EOF
$gi_subfolders
EOF
    if [ "$gi_new" != "$gi_root" ]; then
        # the descriptions waiting are for the list of the folder before
        [ -z "$gi_root" ] || gi_flush_desc
        gi_root=$gi_new
        [ "$gi_root" = "$gi_console" ] || gi_lists_from_console
    fi
    gi_rel="${1#"$gi_root"/}"
    [ "$gi_root" = "$gi_console" ] || gi_media_from_console
}

# What earlier versions wrote in Roms/<console> goes to the folder: moved,
# not downloaded again. The lists are copied, without the folder in the paths.
gi_lists_from_console() {
    gi_sub=${gi_root#"$gi_console"/}
    if [ ! -s "$gi_root/gamelist.xml" ] && [ -s "$gi_console/gamelist.xml" ] &&
        grep -qF "<path>./$gi_sub/" "$gi_console/gamelist.xml"; then
        awk -v old="<path>./$gi_sub/" '{
            while ((i = index($0, old)) > 0)
                $0 = substr($0, 1, i - 1) "<path>./" substr($0, i + length(old))
            print
        }' "$gi_console/gamelist.xml" > "$gi_root/gamelist.xml.tmp" &&
            grep -q '</gameList>' "$gi_root/gamelist.xml.tmp" &&
            mv -f "$gi_root/gamelist.xml.tmp" "$gi_root/gamelist.xml"
        rm -f "$gi_root/gamelist.xml.tmp"
    fi
    if [ ! -e "$gi_root/media/.gameinfo_none" ] && [ -s "$gi_console/media/.gameinfo_none" ]; then
        mkdir -p "$gi_root/media"
        awk -v old="$gi_sub/" '{
            i = index($0, " ")
            if (i > 0 && substr($0, i + 1, length(old)) == old)
                print substr($0, 1, i) substr($0, i + 1 + length(old))
        }' "$gi_console/media/.gameinfo_none" > "$gi_root/media/.gameinfo_none"
    fi
}

gi_media_from_console() {
    [ -d "$gi_console/media" ] || return 0
    for gi_file in "box2dfront/$gi_name.png" "box2dback/$gi_name.png" "box3d/$gi_name.png" \
        "screenshot/$gi_name.png" "screenshot/$gi_name-1.png" "videos/$gi_name.mp4" "manuals/$gi_name.pdf"; do
        [ -f "$gi_console/media/$gi_file" ] && [ ! -e "$gi_root/media/$gi_file" ] || continue
        mkdir -p "$gi_root/media/${gi_file%%/*}" &&
            mv "$gi_console/media/$gi_file" "$gi_root/media/$gi_file"
    done
}

# ScreenScraper has no such media for this game: not asked again.
gi_none() { # item
    mkdir -p "$gi_root/media"
    echo "$1 $gi_rel" >> "$gi_root/media/.gameinfo_none"
}

# ScreenScraper has no such game. A ROM with its cover was skipped before
# Game Info existed; without this it was looked up again at every scraping
# for the Game Info it lacks (and the lookups count in the daily quota).
# Without a cover it is still looked up again, as before.
gi_no_game() {
    [ "$ss_nomatch" = 1 ] && [ "$cover_present" = true ] || return 0
    for gi_item in $gi_todo; do
        gi_none "$gi_item"
    done
}

# Gets the missing items ($1, one per line) for this ROM. Prints a line per
# item and counts them in GameInfo_Success / GameInfo_Fail.
gi_download() {
    for gi_item in $1; do
        gi_done=1
        gi_url=""
        case "$gi_item" in
            desc)
                gi_write_desc && gi_done=0 ;;
            box2dfront | box2dback | box3d)
                case "$gi_item" in
                    box2dfront) gi_type=box-2D ;;
                    box2dback) gi_type=box-2D-back ;;
                    box3d) gi_type=box-3D ;;
                esac
                gi_url=$(gi_media_url "$gi_type")
                [ -n "$gi_url" ] && gi_fetch "$gi_url&$GI_PICTURE_SIZE&outputformat=png" \
                    "$gi_root/media/$gi_item/$gi_name.png" png && gi_done=0
                if [ $gi_done -eq 0 ] && gi_plain "$gi_root/media/$gi_item/$gi_name.png"; then
                    rm -f "$gi_root/media/$gi_item/$gi_name.png"
                    gi_done=1
                    gi_url= # there is none: not asked again
                fi
                [ -n "$gi_url" ] || gi_none "$gi_item" ;;
            screenshot)
                gi_url=$(gi_media_url ss)
                [ -n "$gi_url" ] && gi_fetch "$gi_url&$GI_PICTURE_SIZE&outputformat=png" \
                    "$gi_root/media/screenshot/$gi_name.png" png && gi_done=0
                [ -n "$gi_url" ] || gi_none screenshot
                # The title screen as a second screenshot, when there is one.
                gi_url=$(gi_media_url sstitle)
                [ $gi_done -eq 0 ] && [ -n "$gi_url" ] && [ ! -f "$gi_root/media/screenshot/$gi_name-1.png" ] &&
                    gi_fetch "$gi_url&$GI_PICTURE_SIZE&outputformat=png" \
                        "$gi_root/media/screenshot/$gi_name-1.png" png ;;
            video)
                gi_url=$(gi_media_url video-normalized)
                [ -n "$gi_url" ] || gi_url=$(gi_media_url video)
                [ -n "$gi_url" ] && gi_fetch "$gi_url" "$gi_root/media/videos/$gi_name.mp4" mp4 && gi_done=0
                [ -n "$gi_url" ] || gi_none video ;;
            manual)
                gi_url=$(gi_media_url manuel)
                [ -n "$gi_url" ] && gi_fetch "$gi_url" "$gi_root/media/manuals/$gi_name.pdf" pdf && gi_done=0
                [ -n "$gi_url" ] || gi_none manual ;;
        esac
        if [ $gi_done -eq 0 ]; then
            echo -e "  Game Info $gi_item: ${GREEN}OK${NONE}"
            GameInfo_Success=$((GameInfo_Success + 1))
        else
            echo -e "  Game Info $gi_item: ${YELLOW}not found${NONE}"
            GameInfo_Fail=$((GameInfo_Fail + 1))
        fi
    done
}

saveMetadata=false
# gamelist.xml is written every 25 descriptions, and when the scraping ends.
# Closed before the end (the menu closes its terminal, close_terminal, which
# hangs up this script; B, a TERM), the ones waiting are written first. Only
# a SIGKILL or a power cut loses them: their ROMs are asked again next time.
GI_DESC_BATCH=25
trap gi_flush_desc EXIT
# PIPE too: the progress screen closed while this was writing to it
trap 'gi_flush_desc; exit 1' HUP INT TERM PIPE
clear
printf '\033[31;1m'
echo -e "\n*****************************************************"
echo -e "******************* SCREENSCRAPER *******************"
echo -e "*****************************************************\n\n"
printf '\033[0m'



#We check for existing credentials

ScraperConfigFile=/mnt/SDCARD/.tmp_update/config/scraper.json
if [ -f "$ScraperConfigFile" ]; then

    config=$(cat $ScraperConfigFile)
	
	MediaType=$(echo "$config" | jq -r '.ScreenscraperMediaType')
	SelectedRegion=$(echo "$config" | jq -r '.ScreenscraperRegion')
	echo "Scraping $CurrentSystem..."
	echo "Media Type: $MediaType"
	echo "Current Region: $SelectedRegion"
    userSS=$(echo "$config" | jq -r '.screenscraper_username')
    passSS=$(echo "$config" | jq -r '.screenscraper_password')
    ScrapeInBackground=$(echo "$config" | jq -r '.ScrapeInBackground')
	# Game Info media: missing key = the default list, "none" = only covers.
	GameInfoMedia=$(echo "$config" | jq -r '.ScreenscraperGameInfo // empty')
	[ -n "$GameInfoMedia" ] || GameInfoMedia=$GI_DEFAULT
	[ "$GameInfoMedia" = "none" ] && GameInfoMedia=""
	u=$(echo "U2FsdGVkX18PKpoEvELyE+5xionDX8iRxAIxJj4FN1U=" | openssl enc -aes-256-cbc -d -a -pbkdf2 -iter 10000 -salt -pass pass:"3x0tVD3jZvElZWRt3V67QQ==")
	p=$(echo "U2FsdGVkX1/ydn2FWrwYcFVc5gVYgc5kVaJ5jDOeOKE=" |openssl enc -aes-256-cbc -d -a -pbkdf2 -iter 10000 -salt -pass pass:"RuA29ch3zVoodAItmvKKmZ+4Au+5owgvV/ztqRu4NjI=")
	# Regions order management
	regionsDB="/mnt/SDCARD/.tmp_update/script/scraper/screenscraper_database/regions.db"
	RegionOrder=$(sqlite3 $regionsDB "SELECT ss_tree || ';' || ss_fallback FROM regions WHERE ss_nomcourt = '$SelectedRegion';")
# we split the RegionOrder in each region variable (do not indent)
IFS=';' read -r Region1 Region2 Region3 Region4 Region5 Region6 Region7 Region8 <<EOF
$RegionOrder
EOF

    if [ "$userSS" = "null" ] || [ "$passSS" = "null" ] || [ "$userSS" = "" ] || [ "$passSS" = "" ]; then
        userStored="false"
    else
        userStored="true"
        echo "screenscraper username: $userSS"
        echo -e "screenscraper password: xxxx (hidden)\n\n"
    fi
fi



# TODO : improve or remove this part (now in options)
# SCRAPER_NO_ACCOUNT_PROMPT: set by "Scrape all favorites" after its first
# game, so the account question comes once, not for every game.
if [ "$userStored" = "false" ] && ! [ "$ScrapeInBackground" = "true" ] && [ -z "$SCRAPER_NO_ACCOUNT_PROMPT" ]; then
    while true; do
	    Mychoice=$( echo -e "No\nYes\nScreenscraper information" | /mnt/SDCARD/.tmp_update/script/shellect.sh -t "--== ADD A SCREENSCRAPER ACCOUNT? ==--" -b "Menu: Exit      A: Validate")
        
        if [ "$Mychoice" = "Yes" ]; then
			clear
			echo -ne "\e[?25h"  # display the cursor
			for _kb in "Press X to display the keyboard." "Press A to enter a key." "Press L1 for shift." "Press R1 for backspace." "Press Enter to validate."; do keys_red "$_kb"; echo; done; echo -e "\n\n\nEnter your screenscraper username.\n\n"
			readline -m "username: "
			userSS=$(cat /tmp/readline.txt)
			userSS="${userSS// /}"  # removing spaces
			rm /tmp/readline.txt
			config=$(cat $ScraperConfigFile)
			config=$(echo "$config" | jq --arg user "$userSS" '.screenscraper_username = $user')
			echo "$config" > $ScraperConfigFile
			# read -p "username : " userSS
			sync
			clear
			echo -ne "\e[?25h"  # display the cursor
			for _kb in "Press X to display the keyboard." "Press A to enter a key." "Press L1 for shift." "Press R1 for backspace." "Press Enter to validate."; do keys_red "$_kb"; echo; done; echo -e "\n\n\nEnter your screenscraper password.\n\n"
			readline -m "password: "
			passSS=$(cat /tmp/readline.txt)
			passSS="${passSS// /}"  # removing spaces
			rm /tmp/readline.txt
			config=$(cat $ScraperConfigFile)
			config=$(echo "$config" | jq --arg pass "$passSS" '.screenscraper_password = $pass')
			echo "$config" > $ScraperConfigFile
			# read -p "password : " passSS
			sync
			clear
			break

        elif [ "$Mychoice" = "Screenscraper information" ]; then
			clear
			Screenscraper_information
        else
			clear
			break
        fi

    done
fi


		
clear
echo -e "\n*****************************************************"
echo -e "******************* SCREENSCRAPER *******************"
echo -e "*****************************************************\n\n"
# "Scrape all favorites" (menu.sh): which game of how many
[ -n "$SCRAPER_PROGRESS" ] && echo -e "$SCRAPER_PROGRESS\n"

echo "Scraping $CurrentSystem..."
echo "Media Type: $MediaType"
echo "Current Region: $SelectedRegion"
echo "Game Info: ${GameInfoMedia:-off}"

if [ "$userStored" = "true" ]; then
	echo "screenscraper username: $userSS"
	echo -e "screenscraper password: xxxx (hidden)\n\n"
else
	echo -e "screenscraper account not configured.\n\n"
fi
# For the URLs only: & # % + and spaces in the login would cut the request.
userSS_url=$(printf %s "$userSS" | jq -sRr @uri)
passSS_url=$(printf %s "$passSS" | jq -sRr @uri)

####################################################################################################################################
 #ls /mnt/SDCARD/Roms/$CurrentSystem
 get_ssSystemID $CurrentSystem

 #ls /mnt/SDCARD/Roms/$CurrentSystem
 mkdir -p /mnt/SDCARD/Roms/$CurrentSystem/Imgs > /dev/null

# Before "set -f": it looks at every config.json
. "$sysdir/script/scraper/rom_folders.sh"
gi_console="/mnt/SDCARD/Roms/$CurrentSystem"
gi_subfolders=$(rom_subfolders "$CurrentSystem")
gi_root=

# =================
#this is a trick to manage spaces from find command, do not indent or modify
IFS='
'
set -f
# =================


#Roms loop


#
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
	! -name '.*' ! -name '*.xml' ! -name '*.xml.tmp' ! -name '*.xml.entry' ! -name '*.xml.one' ! -name '*.miyoocmd' ! -name '*.cfg' ! -name '*.db' \
	! -path '*/Imgs/*' ! -path '*/.*/*' -name "*$(name_pattern "$CurrentRom")*"
}

# 0 while the SD card has room for more: with less than SCRAPER_MIN_FREE_KB
# free (200 MB) the scraping stops. Each game can bring several pictures, and
# a full card makes saves and settings written later fail. No answer from
# df: go on, as before.
card_has_room() {
    _free=$(df -k /mnt/SDCARD 2> /dev/null | tail -n 1 | awk '{print $(NF-2)}')
    case "$_free" in '' | *[!0-9]*) return 0 ;; esac
    [ "$_free" -ge "${SCRAPER_MIN_FREE_KB:-204800}" ]
}

for file in $(rom_files | progress_total); do
    echo "-------------------------------------------------"
	gameIDSS=""
	url=""
    let romcount++;
    
    # Cleaning up names
    romName=${file##*/}
    romNameNoExtension=${romName%.*}
	echo $romNameNoExtension	
    [ -n "$PROGRESS_UI" ] && echo "@@item $romcount $romNameNoExtension"
    

    
    #echo $romNameTrimmed # for debugging


	# Game Info media this ROM still misses (see gi_missing).
	gi_name="$romNameNoExtension"
	gi_set_root "$file"
	gi_todo=$(gi_missing)
	cover_present=false
	[ -f "/mnt/SDCARD/Roms/$CurrentSystem/Imgs/$romNameNoExtension.png" ] && cover_present=true

	if [ "$cover_present" = true ] && [ -z "$gi_todo" ]; then
		echo -e "${YELLOW}already Scraped !${NONE}"
		let Scrap_notrequired++;
	
	else
		# Only for a game to look up: with most of a console done these
		# were five programs for every game that needs nothing.
		if ! card_has_room; then
			echo "Less than 200 MB free on the SD card: scraping stopped."
			break
		fi
		romNameTrimmed="${romNameNoExtension/".nkit"/}"
		romNameTrimmed="${romNameTrimmed//"!"/}"
		romNameTrimmed="${romNameTrimmed//"&"/}"
		romNameTrimmed="${romNameTrimmed/"Disc "/}"
		romNameTrimmed="${romNameTrimmed/"Rev "/}"
		romNameTrimmed="$(echo "$romNameTrimmed" | sed -e 's/ ([^()]*)//g' -e 's/ [[A-z0-9!+]*]//g' -e 's/([^()]*)//g' -e 's/[[A-z0-9!+]*]//g')"
		romNameTrimmed="${romNameTrimmed//" - "/"%20"}"
		romNameTrimmed="${romNameTrimmed/"-"/"%20"}"
		romNameTrimmed="${romNameTrimmed//" "/"%20"}"
		rom_size=$(stat -c%s "$file")
		url="https://www.screenscraper.fr/api2/jeuInfos.php?devid=${u#???}&devpassword=${p%??}&softname=onion&output=json&ssid=${userSS_url}&sspassword=${passSS_url}&crc=&systemeid=${ssSystemID}&romtype=rom&romnom=${romNameTrimmed}.zip&romtaille=${rom_size}"
    	search_on_screenscraper
    	
    	# Don't check art if we didn't get screenscraper game ID
        if ! [ "$gameIDSS" -eq "$gameIDSS" ] 2> /dev/null; then
			# Last chance : we search thanks to rom checksum
			MAX_FILE_SIZE_BYTES=52428800  #50MB
			
			if [ "$rom_size" -gt "$MAX_FILE_SIZE_BYTES" ]; then
				ss_no_checksum
				let Scrap_Fail++;
				gi_no_game
				continue;
				
			else
				echo -n "CRC check..."
				CRC=$(xcrc "$file")
				echo " $CRC"
				# !!! systemid must not be specified, it impacts the search by CRC but not romtaille (must be > 2 however) or romnom. Most of other parameters than CRC are useless for the request but helps to fill SS database
				url="https://www.screenscraper.fr/api2/jeuInfos.php?devid=${u#???}&devpassword=${p%??}&softname=onion&output=json&ssid=${userSS_url}&sspassword=${passSS_url}&crc=${CRC}&systemeid=&romtype=rom&romnom=${romNameTrimmed}.zip&romtaille=${rom_size}"  
				search_on_screenscraper
				if ! [ "$gameIDSS" -eq "$gameIDSS" ] 2> /dev/null; then	
					echo -e "${RED}Failed to get game ID${NONE}"
					let Scrap_Fail++;
					gi_no_game
					continue;
				fi
				
				RealgameName=$(echo "$api_result" | jq -r '.response.jeu.noms[0].text')
				echo Real name found : "$RealgameName"
			fi

        fi
		
        echo "gameID = $gameIDSS"

		gi_game="$api_result"
        
		api_result=$(echo $api_result | jq '.response.jeu.medias')
		gi_medias="$api_result"



# for debugging :
# echo -e "Region1: $Region1\nRegion2: $Region2\nRegion3: $Region3\nRegion4: $Region4\nRegion5: $Region5\nRegion6: $Region6\nRegion7: $Region7\nRegion8: $Region8\n$MediaType"
# MediaType="box-2D"
# region1="eu"
# echo "$api_result" | jq --arg MediaType "$MediaType"  --arg Region1 "$region1"  --arg Region2 "$region2" 'map(select(.type == $MediaType)) | sort_by(if .region == $Region1 then 0 elif .region == $Region2 then 1 else 8 end)'
	# Old way:
	# MediaURL=$(echo "$api_result" | jq --arg MediaType "$MediaType" --arg Region "$region" '.response.jeu.medias[] | select(.type == $MediaType) | select(.region == $region) | .url' | head -n 1)
	# MediaURL=$(echo "$api_result" | jq --arg MediaType "$MediaType" --arg Region "$region" '.[] | select(.type == $MediaType) | select(.region == $region) | .url' | head -n 1)


			# this jq query will search all the images of type "MediaType" and will display it by order defined in RegionOrder
			MediaURL=$(echo "$api_result" | jq -r --arg MediaType "$MediaType" \
									--arg Region1 "$Region1" \
									--arg Region2 "$Region2" \
									--arg Region3 "$Region3" \
									--arg Region4 "$Region4" \
									--arg Region5 "$Region5" \
									--arg Region6 "$Region6" \
									--arg Region7 "$Region7" \
									--arg Region8 "$Region8" \
									'map(select(.type == $MediaType)) |
									  sort_by(if .region == $Region1 then 0
											elif .region == $Region2 then 1
											elif .region == $Region3 then 2
											elif .region == $Region4 then 3
											elif .region == $Region5 then 4
											elif .region == $Region6 then 5
											elif .region == $Region7 then 6
											elif .region == $Region8 then 7
											else 8 end) |
									.[0].url' | head -n 1)


        # The game's result on the progress screen when no line says it
        # ("Scraped!" is counted there by itself): set below, decided after
        # the Game Info media. A game whose cover was there and that got its
        # Game Info media counted nowhere (FOUND stayed 0, 4.5.1 beta 6).
        gi_result=
        gi_before=$GameInfo_Success
        if [ "$cover_present" = true ]; then
            echo -e "${YELLOW}Cover already there${NONE}"
            let Scrap_notrequired++
            gi_result=skipped
        elif [ -z "$MediaURL" ] || [ "$MediaURL" = null ]; then 
            echo -e "${YELLOW}Game matches but no media found!${NONE}"
            let Scrap_Fail++
            gi_result=notfound
        else
        
        # echo -e "Downloading Images for $romNameNoExtension \nScreenscraper ID : $gameIDSS \n url :$MediaURL\n\n"        # for debugging

        # Not through a script written with the URL and the ROM's name in it:
        # the shell read them again, so a $ in the name lost the cover, and
        # what the server answers could have been run as a command.
		if gi_fetch "$MediaURL&maxwidth=250&maxheight=360" "/mnt/SDCARD/Roms/$CurrentSystem/Imgs/$romNameNoExtension.png" png; then
			echo -e "${GREEN}Scraped!${NONE}"
			let Scrap_Success++;
		else
			echo -e "${RED}Download failed.${NONE}"
			let Scrap_Fail++;
			gi_result=notfound
		fi
        fi

        # Game Info media (description, boxes, screenshots...), whatever
        # happened to the cover.
        [ -n "$gi_todo" ] && gi_download "$gi_todo"
        # Something new for the game: found, even without a new cover.
        # PROGRESS_RESULTS: Favorites, where the menu's loop says the total
        # and the item (a game with its cover that only got Game Info media
        # counted nowhere there: machiavallian).
        if [ -n "$gi_result" ] && [ -n "$PROGRESS_UI$PROGRESS_RESULTS" ]; then
            [ "$GameInfo_Success" -gt "$gi_before" ] && gi_result=found
            echo "@@$gi_result"
        fi
        
        
        #pngscale "/mnt/SDCARD/Roms/$CurrentSystem/Imgs/$romNameNoExtension.png" "/mnt/SDCARD/Roms/$CurrentSystem/Imgs/$romNameNoExtension.png"
		
    fi
   

		#####################################################################################################################################
    #   saveMetadata=false
    
    #   if [ $saveMetadata == true ]; then
    #       mkdir -p /mnt/SDCARD/Roms/$CurrentSystem/info > /dev/null
    #   
    #       if [ -f "/mnt/SDCARD/Roms/$CurrentSystem/info/$romNameNoExtension.txt" ]; then
    #           echo -e "${YELLOW}Metadata already Scraped !${NONE}"
    #       else
    #           genre_array=$( echo $api_result | jq -r '[foreach .response.jeu.genres[].noms[] as $item ([[],[]]; if $item.langue == "en" then $item.text else "" end)]'  )
    #           echo "" >> "/mnt/SDCARD/Roms/$CurrentSystem/info/$romNameNoExtension.txt"
    #           echo game: $romNameNoExtension >> "/mnt/SDCARD/Roms/$CurrentSystem/info/$romNameNoExtension.txt"
    #           echo file: $romName >> "/mnt/SDCARD/Roms/$CurrentSystem/info/$romNameNoExtension.txt"
    #           echo developer: $( echo $api_result | jq -r  '.response.jeu.developpeur.text' ) >> "/mnt/SDCARD/Roms/$CurrentSystem/info/$romNameNoExtension.txt"
    #           echo publisher: $( echo $api_result | jq -r  '.response.jeu.editeur.text'  ) >> "/mnt/SDCARD/Roms/$CurrentSystem/info/$romNameNoExtension.txt"
    #           echo genre: $( echo $genre_array | jq '. - [""] | join(", ")' ) | sed 's/[\"]//g' >> "/mnt/SDCARD/Roms/$CurrentSystem/info/$romNameNoExtension.txt"
    #           echo description: $( echo $api_result | jq -r  '.response.jeu.synopsis[0].text'  ) >> "/mnt/SDCARD/Roms/$CurrentSystem/info/$romNameNoExtension.txt"
    #           echo release: $( echo $api_result | jq -r  '.response.jeu.dates[0].text'  ) >> "/mnt/SDCARD/Roms/$CurrentSystem/info/$romNameNoExtension.txt"
    #           echo players: $( echo $api_result | jq -r  '.response.jeu.joueurs.text'  ) >> "/mnt/SDCARD/Roms/$CurrentSystem/info/$romNameNoExtension.txt"
    #           echo rating: $( echo $api_result | jq -r  '.response.jeu.classifications[0].text'  ) >> "/mnt/SDCARD/Roms/$CurrentSystem/info/$romNameNoExtension.txt"
    #           echo -e "Metadata saved to :\n/mnt/SDCARD/Roms/$CurrentSystem/info/$romNameNoExtension.txt"
    #       fi
    #   fi
		#####################################################################################################################################
				
#TODO : get manual	
				


done

# The descriptions still waiting go into gamelist.xml.
gi_flush_desc


echo -e "\n--------------------------"
echo "Total scanned roms   : $romcount"
echo "--------------------------"
echo "Successfully scraped: $Scrap_Success"
echo "Alread present       : $Scrap_notrequired"
echo "Failed or not found  : $Scrap_Fail"
if [ -n "$GameInfoMedia" ]; then
	echo "Game Info items      : $GameInfo_Success"
	echo "Game Info not found  : $GameInfo_Fail"
fi
echo -e "--------------------------\n"	 
# A moment to read the summary in the terminal; the new UI (SCRAPER_NATIVE)
# shows it on its own screen. Scrape favorites runs this for every game:
# 46 s of waiting for 23 games (machiavallian).
[ -n "$SCRAPER_NATIVE" ] || sleep 2
echo "********   Screenscraper scraping finished   ********"

echo ondemand > /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor
