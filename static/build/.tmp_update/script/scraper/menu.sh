#!/bin/sh
#echo $0 $*    # for debugging

sysdir=/mnt/SDCARD/.tmp_update
. "$sysdir/script/scraper/rom_folders.sh"
PATH="$sysdir/bin:$PATH"
LD_LIBRARY_PATH="$LD_LIBRARY_PATH:/mnt/SDCARD/.tmp_update/lib:$sysdir/lib/parasyte"


romname=$(basename "$1")
CurrentSystem=$(echo "$1" | grep -o '/Roms/[^/]*' | cut -d'/' -f3)
romNameNoExtension=${romname%.*}
romimage="/mnt/SDCARD/Roms/$CurrentSystem/Imgs/$romNameNoExtension.png"
ScraperConfigFile=/mnt/SDCARD/.tmp_update/config/scraper.json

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

# A job with nothing else to show (looking for files, deleting them): its
# message, until ui_busy_end. In the terminal, the message is printed.
ui_busy() { # message
    echo "$1"
}
ui_busy_end() {
    :
}

# Before the long jobs (all the roms of a console, all favorites, all
# consoles): a long session keeps the device busy for a long time, hot, on
# its battery (a Mini Flip froze 5-10 minutes into one, 4.5.1 beta 4). A
# frozen device: POWER held down to switch it off (10 s on the Mini Plus and
# Flip, keymon's setting of the PMIC). A
# starts it; MENU closes the scraper (pressMenu2Kill) as in its menus.
# Returns 1 when the terminal is gone. $ScrapeInBackground: set by the
# caller from the configuration.
Long_Scraping_Warning() { # title [first line]
    clear
    _lw_cols=$(stty size 2> /dev/null | cut -d' ' -f2)
    case $_lw_cols in '' | *[!0-9]*) _lw_cols=53 ;; esac
    _lw_title="--== $1 ==--"
    _lw_pad=$(( (_lw_cols - ${#_lw_title}) / 2 ))
    [ "$_lw_pad" -lt 0 ] && _lw_pad=0
    printf "%${_lw_pad}s"'\033[31;1m%s\033[0m\n\n' "" "$_lw_title"
    [ -n "$2" ] && printf '%s\n\n' "$2"
    printf '\033[33;1m%s\033[0m\n' "Long scraping sessions are not recommended:"
    echo "the device works hard for a long time, heats up"
    echo "and drains the battery."
    echo
    echo "For large collections, scraping on a PC is"
    echo "faster and safer."
    echo
    if [ "$ScrapeInBackground" = "true" ]; then
        echo "It runs in the background once this menu closes."
    else
        echo "You can stop at any time with MENU."
    fi
    echo "If it freezes, hold POWER for at least 10 seconds"
    echo "until the device turns off."
    echo
    keys_red "Press A to start, MENU to cancel."
    while IFS= read -n 1 -s -r _lw_key; do
        [ "$_lw_key" = " " ] && return 0
    done
    return 1
}

# Close the terminal this menu runs in (SIGTERM, as "pkill st" did).
# "pkill st" matched any process with "st" in its name (hostapd,
# installUI): only our own st is asked to quit, as shellect.sh's
# quit_terminal does. It hangs up this script.
close_terminal() {
    _ct_pid=$$
    while [ "$_ct_pid" -gt 1 ] 2> /dev/null; do
        _ct_stat=$(cat "/proc/$_ct_pid/stat" 2> /dev/null) || break
        _ct_comm=${_ct_stat#*\(}
        _ct_comm=${_ct_comm%%)*}
        if [ "$_ct_comm" = st ]; then
            kill -TERM "$_ct_pid"
            break
        fi
        # Fields after the name: state, then the parent's pid.
        set -- ${_ct_stat##*) }
        _ct_pid=$2
    done
}

# The keys at the bottom of every menu (shellect right-aligns them) and the
# titles, centred, in capitals: the same layout in every menu.
FootValidate="Menu: Exit      A: Validate"
FootToggle="Menu: Exit      A: On/Off"

# ---- New UI --------------------------------------------------------------
# Scraper.sh runs this menu outside the terminal with SCRAPER_NATIVE=1 (the
# terminal is still there for the tests and for SCRAPER_NATIVE unset):
# - the menus are drawn by prompt (shellect.sh's native mode), with
#   "Scraper" before their title;
# - what used to be printed before "Press A" is collected in a file and
#   shown by prompt above a Continue button;
# - the scraping itself is shown by progressUI (the scrapers say where they
#   are with "@@total" and "@@item");
# - the username and password are typed on RedOnion's keyboard (kbinput,
#   as Rename ROM): ui_readline.
ui_scraper_label() { # script -> "Screenscraper"
    case $1 in
        *screenscraper*) echo Screenscraper ;;
        *launchbox*) echo LaunchBox ;;
        *retroarch*) echo RetroArch ;;
        *) echo Scraper ;;
    esac
}

# The username or password, in /tmp/readline.txt. With the new UI, on
# RedOnion's keyboard (kbinput, as Rename ROM): the terminal's, opened
# with X and confirmed with a hidden Enter key, was hard to use
# (MeowMan: "how the heck do you hit enter?"). Cancelled (B), the value
# stays as it was (current), not emptied; "prefill" shows it on the
# keyboard (not for the password, hidden in the menu).
ui_readline() { # what to enter, prompt, [current value], [prefill: 1]
    _rl_help="Press X to display the keyboard.|Press A to enter a key.|Press L1 for shift.|Press R1 for backspace.|Press Enter to validate."
    if [ -n "$SCRAPER_NATIVE" ]; then
        _rl_init=
        [ "$4" = 1 ] && _rl_init=$3
        _rl_title="SCREENSCRAPER $(echo "${2%: }" | tr a-z A-Z)"
        if _rl_out=$(LD_PRELOAD=/mnt/SDCARD/miyoo/lib/libpadsp.so "$sysdir/bin/kbinput" -i "$_rl_init" -t "$_rl_title" 2> /dev/null); then
            # kbinput ends with "RESULT:" and the value on the next line
            printf '%s\n' "$_rl_out" | sed -n '/^RESULT:$/{n;p;q;}' > /tmp/readline.txt
        else
            printf '%s\n' "$3" > /tmp/readline.txt
        fi
        return
    fi
    clear
    echo -ne "\e[?25h"  # display the cursor
    _ifs=$IFS; IFS="|"
    for _kb in $_rl_help; do keys_red "$_kb"; echo; done
    IFS=$_ifs
    echo -e "\n\n\n$1\n\n"
    readline -m "$2"
}

if [ -n "$SCRAPER_NATIVE" ]; then
    SHELLECT_NATIVE=1
    SHELLECT_PARENT=Scraper
    SHELLECT_NATIVE_PID=$$
    export SHELLECT_NATIVE SHELLECT_PARENT SHELLECT_NATIVE_PID
    ui_screen=/tmp/scraper_screen.txt
    : > "$ui_screen"
    exec > "$ui_screen" 2>&1
    clear() { : > "$ui_screen"; }

    # The text printed since the last clear, without colours, separator
    # lines and the blank lines at the ends.
    ui_message() {
        _esc=$(printf '\033')
        sed -e "s/${_esc}\[[0-9;?]*[A-Za-z]//g" -e '/^[ =*-]*$/d' "$ui_screen" | head -n 14
    }

    press_a() { # prompt
        _msg=$(ui_message)
        prompt -t "Scraper" -m "${_msg:- }" "Continue" > /dev/null
        : > "$ui_screen"
    }

    # The text printed goes to $ui_screen and shows only at the next
    # message: the screen stayed black while Delete media of deleted games
    # looked for the files and deleted them (machiavallian). infoPanel
    # --persistent stays up until its flag (as runtime.sh's loading
    # screen); it is gone before the next screen (prompt) opens.
    ui_busy() { # message
        rm -f /tmp/dismiss_info_panel
        infoPanel -t Scraper -m "$1" --persistent > /dev/null 2>&1 &
        ui_busy_pid=$!
    }
    ui_busy_end() {
        [ -n "$ui_busy_pid" ] || return 0
        touch /tmp/dismiss_info_panel
        wait "$ui_busy_pid" 2> /dev/null
        ui_busy_pid=
    }

    Long_Scraping_Warning() { # title [first line]
        _t=$(printf '%s' "$1" | tr 'A-Z' 'a-z')
        _t="$(printf '%s' "$_t" | cut -c1 | tr 'a-z' 'A-Z')$(printf '%s' "$_t" | cut -c2-)"
        _m="Long scraping sessions are not recommended:\nthe device works hard for a long time,\nheats up and drains the battery.\nFor large collections, a PC is faster and safer."
        if [ "$ScrapeInBackground" = "true" ]; then
            _m="$_m\nIt runs in the background once this menu closes."
        else
            _m="$_m\nYou can stop at any time with B."
        fi
        _m="$_m\nIf it freezes, hold POWER for 10 seconds."
        [ -n "$2" ] && _m="$2\n$_m"
        prompt --dialog -p Scraper -t "$_t" -m "$_m" "Start" "Cancel" > /dev/null
        [ $? -eq 0 ]
    }

    close_terminal() {
        rm -f /tmp/stay_awake
        exit 0
    }

    # The account question the scrapers ask before scraping, asked here:
    # the scrapers' output goes to the progress screen.
    Native_Account_Question() {
        [ "$ScrapeInBackground" = "true" ] && return
        config=$(cat "$ScraperConfigFile")
        userSS=$(echo "$config" | jq -r '.screenscraper_username')
        passSS=$(echo "$config" | jq -r '.screenscraper_password')
        [ "$userSS" = "null" ] || [ "$passSS" = "null" ] || [ -z "$userSS" ] || [ -z "$passSS" ] || return
        while true; do
            # -m: MENU comes back as exit 2 instead of killing the main
            # shell, since this often runs in a subshell
            # ("(onerom=0; Launch_Scraping;)"), which then went on to
            # scrape over MainUI. MENU leaves the scraper.
            Mychoice=$(echo -e "No\nYes\nScreenscraper information" | /mnt/SDCARD/.tmp_update/script/shellect.sh -m -t "--== ADD A SCREENSCRAPER ACCOUNT? ==--")
            [ $? -eq 2 ] && exit 0
            case "$Mychoice" in
                Yes)
                    for _which in username password; do
                        ui_readline "Enter your ScreenScraper $_which." "$_which: "
                        _val=$(cat /tmp/readline.txt 2> /dev/null)
                        _val="${_val// /}"
                        rm -f /tmp/readline.txt
                        config=$(cat $ScraperConfigFile)
                        config=$(echo "$config" | jq --arg v "$_val" ".screenscraper_$_which = \$v")
                        echo "$config" > $ScraperConfigFile
                        sync
                    done
                    break ;;
                "Screenscraper information") Screenscraper_information ;;
                *) break ;;
            esac
        done
        export SCRAPER_NO_ACCOUNT_PROMPT=1
    }
fi

# The tips the progress screen shows in turn with "If it freezes...".
scraper_tips() {
    echo "@@tip B stops at any time: what is scraped so far is kept."
    echo "@@tip Covers go to Roms/<console>/Imgs: what a game already has is not downloaded again."
    echo "@@tip For big collections a PC is faster (Skraper, for example)."
    echo "@@tip A free ScreenScraper account doubles the requests per day."
    echo "@@tip Background scraping (Configuration) lets you play meanwhile."
    echo "@@tip Long sessions drain the battery: keep the console charging."
}

# The source that runs after this one (screenscraper, launchbox), its
# name; nothing after the last one enabled, or for a single game (it goes
# on only while the cover is missing). The progress screen says it (A
# NEXT / B STOP): "A CLOSE" went on to it as if the scraping started over
# (AyeChihuahua, 4.5.1 beta 9).
scraper_next_after() { # source
    [ -n "$onerom" ] && return
    case $1 in
        screenscraper)
            [ "$Launchbox_enabled" = "true" ] && echo LaunchBox && return ;;
        launchbox) ;;
        *) return ;;
    esac
    [ "$Retroarch_enabled" = "true" ] && echo RetroArch
}

# The processes started by a process (read from /proc: BusyBox's pgrep may
# have no -P).
child_pids() { # pid
    for _st in /proc/[0-9]*/stat; do
        _l=$(cat "$_st" 2> /dev/null) || continue
        _l=${_l##*) }
        _pp=${_l#* }
        _pp=${_pp%% *}
        [ "$_pp" = "$1" ] || continue
        _c=${_st#/proc/}
        echo "${_c%/stat}"
    done
}

# A signal to a process's own processes, theirs, then to it.
kill_tree() { # signal pid
    for _c in $(child_pids "$2"); do
        kill_tree "$1" "$_c"
    done
    kill "-$1" "$2" 2> /dev/null
}

# Stopping a scraper (B): TERM runs its trap, which writes the descriptions
# still waiting. ash runs a trap only once the command in progress ends, and
# a curl or wget stuck on a dead Wi-Fi link held it for minutes, the screen
# gone and no key working (the scraper's own tip says to hold POWER then):
# its own processes are stopped too. Up to 5 s for the trap, then whatever
# is left is killed.
stop_scraper() { # pid
    kill -TERM "$1" 2> /dev/null
    for _c in $(child_pids "$1"); do
        kill_tree TERM "$_c"
    done
    _n=0
    while kill -0 "$1" 2> /dev/null && [ $_n -lt 25 ]; do
        sleep 0.2
        _n=$((_n + 1))
    done
    kill -0 "$1" 2> /dev/null && kill_tree KILL "$1"
}

# Mini Flip: no Wi-Fi noise from the speaker while it downloads (keymon's
# speaker_off.h; other models ignore it). Not for background scraping, which
# goes on behind the games. It ends by itself with this script.
speaker_off() {
    echo $$ > /tmp/speaker_off
}

# One scraper on one console (or one game): on the progress screen in the
# new UI, in the terminal otherwise. SCRAPER_NEXT: the next source's name
# (B on the last screen stops before it).
run_scraper() { # script system [rom]
    speaker_off
    if [ -n "$SCRAPER_NATIVE" ]; then
        # The scraper writes into a fifo read by progressUI, not a pipe, so
        # B can stop it at once: in a pipeline it went on until its next
        # line (a download, a quota wait) and died of SIGPIPE, which skipped
        # its TERM trap and lost the Game Info descriptions not yet written.
        _fifo=/tmp/scraper_progress.$$
        rm -f "$_fifo"
        mkfifo "$_fifo" || return 0
        (scraper_tips; export PROGRESS_UI=1 SCRAPER_NO_ACCOUNT_PROMPT=1; exec "$@" < /dev/null) > "$_fifo" 2>&1 &
        _spid=$!
        progressUI -t Scraper -i image -c -s "$2 · $(ui_scraper_label "$1")" ${SCRAPER_NEXT:+-n "$SCRAPER_NEXT"} < "$_fifo"
        _rc=$?
        # stopped with B (or progressUI gone)
        kill -0 "$_spid" 2> /dev/null && stop_scraper "$_spid"
        wait "$_spid" 2> /dev/null
        rm -f "$_fifo"
        [ $_rc -ne 0 ] && close_terminal # stopped with B (or B on the last screen): no next source
        return 0
    fi
    "$@"
}

# A batch (all favorites, all consoles) on the progress screen, as
# run_scraper: through a fifo, not a pipe. In "loop | progressUI", B closed
# the screen but the loop went on until its next line, and a scraper stuck
# on a download (Wi-Fi gone) held the menu with no key working; its TERM
# trap was skipped too. The trap here keeps the loop's shell until its
# scrapers are stopped (stop_scraper reaches them through it), then it ends
# before the next game or console.
run_batch_progress() { # subtitle function
    _fifo=/tmp/scraper_progress.$$
    rm -f "$_fifo"
    mkfifo "$_fifo" || return 0
    (trap 'exit 143' TERM; "$2" < /dev/null) > "$_fifo" 2>&1 &
    _spid=$!
    progressUI -t Scraper -i image -c -s "$1" < "$_fifo"
    kill -0 "$_spid" 2> /dev/null && stop_scraper "$_spid"
    wait "$_spid" 2> /dev/null
    rm -f "$_fifo"
}


# # for debugging
# echo "CurrentSystem : $CurrentSystem"
# echo "romname : $romname"
# echo "romimage : $romimage"
# echo "romNameNoExtension : $romNameNoExtension"
# echo "romimage : $romimage"
# press_a "Press A to continue"



##########################################################################################

Menu_Config()
{
    Option1="Media preferences"
	Option2="Region selection"
	Option3="Scraping sources"
    Option4="Screenscraper: account settings"
    Option5="Toggle background scraping"
    Option7="Screenscraper: Game Info media"
    Option6="Back"
    # Long jobs over many games (zazzagone): here rather than in the main
    # menu, where a wrong press could start hours or days of scraping.
    Option8="Scrape all favorites"
    Option9="Scrape all consoles"
    Option10="Delete media of deleted games: all consoles"

    Mychoice=$( echo -e "$Option1\n$Option2\n$Option3\n$Option4\n$Option5\n$Option7\n$Option8\n$Option9\n$Option10\n$Option6" | /mnt/SDCARD/.tmp_update/script/shellect.sh -t "--== CONFIGURATION ==--" -b "$FootValidate")

    # One case: the menus called here set Option* and Mychoice too, so a
    # test after them could match a value of theirs.
    case "$Mychoice" in
        "") ;;
        "$Option1") Menu_Config_MediaType ;;
        "$Option2") Menu_RegionSelection ;;
        "$Option3") Menu_Config_ScrapingSource ;;
        "$Option4") Menu_Config_SSAccountSettings ;;
        "$Option5") Menu_Config_BackgroundScraping ;;
        "$Option7") Menu_Config_GameInfo ;;
        "$Option8") Scrape_Favorites ;;
        "$Option9") Scrape_All_Consoles ;;
        "$Option10") Clean_Media all ;;
        "$Option6") Menu_Main ;;
    esac

	sync
}


##########################################################################################

Screenscraper_accountState()
{

	clear
	if [ "$userSS" = "null" ] || [ "$passSS" = "null" ] || [ "$userSS" = "" ] || [ "$passSS" = "" ]; then
		echo -e "Login or Password is empty!\nCheck user IDs!\n"
		press_a "Press A to continue"
		return
	fi
	
	echo "Retrieve account information..."
	# Appel de l'API avec curl et stockage de la réponse JSON dans une variable
	url="https://www.screenscraper.fr/api2/ssuserInfos.php?devid=xxx&devpassword=yyy&softname=zzz&output=json&ssid=$(printf %s "$userSS" | jq -sRr @uri)&sspassword=$(printf %s "$passSS" | jq -sRr @uri)"
	api_result=$(curl -k -s "$url")


	if echo "$api_result" | grep -q "^Erreur"; then
		echo -e "Authentification failed.\nCheck user IDs!\n"
		press_a "Press A to continue"
		return
	fi

	# Extraction des informations du JSON
	id=$(echo "$api_result" | jq -r '.response.ssuser.id')
	level=$(echo "$api_result" | jq -r '.response.ssuser.niveau')
	contribution=$(echo "$api_result" | jq -r '.response.ssuser.contribution')
	approvedParticipations=$(echo "$api_result" | jq -r '.response.ssuser.propositionok')
	maxThreads=$(echo "$api_result" | jq -r '.response.ssuser.maxthreads')
	maxDownloadSpeed=$(echo "$api_result" | jq -r '.response.ssuser.maxdownloadspeed')
	requestsToday=$(echo "$api_result" | jq -r '.response.ssuser.requeststoday')
	maxRequestsPerDay=$(echo "$api_result" | jq -r '.response.ssuser.maxrequestsperday')
	maxRequestsPerMinute=$(echo "$api_result" | jq -r '.response.ssuser.maxrequestspermin')
	lastScrape=$(echo "$api_result" | jq -r '.response.ssuser.datedernierevisite')

	# Affichage des informations extraites
	clear
	echo -e "\n*****************************************************"
	echo -e "*************** SCREENSCRAPER ACCOUNT ***************"
	echo -e "*****************************************************\n\n"
	echo -e "\n\n id: $id"
	echo " Level: $level"
	echo " Financial contribution: $contribution"
	echo " Approved participations: $approvedParticipations"
	echo " maxthreads: $maxThreads"
	echo " max download speed: $maxDownloadSpeed"
	echo " requests today: $requestsToday"
	echo " max requests per day: $maxRequestsPerDay"
	echo " max requests per minute: $maxRequestsPerMinute"
	echo -e " Last scrape: $lastScrape\n\n\n\n\n\n\n\n\n\n\n\n"

	press_a "Press A to continue"

}


##########################################################################################


Menu_Config_SSAccountSettings()
{
    
    echo "-------------------------------------------------"
    saveMetadata=false
    clear
    echo "Loading..."
    echo "==================================================="
    
    #We check for existing credentials
    
    if [ -f "$ScraperConfigFile" ]; then
    
        config=$(cat $ScraperConfigFile)
    
        userSS=$(echo "$config" | jq -r '.screenscraper_username')
        passSS=$(echo "$config" | jq -r '.screenscraper_password')
    
    
        if [ "$userSS" = "null" ] || [ "$passSS" = "null" ] || [ "$userSS" = "" ] || [ "$passSS" = "" ]; then
            userStored=false
        else
            userStored=true
        fi
    fi
    
    

        while true; do
			echo "username: $userSS"
			if ! [ -z "$passSS" ]; then
				passwordState="Password: xxxx (hidden)"
			else
				passwordState="Password: (not set)"
			fi
			clear
			Mychoice=$( echo -e "Screenscraper information\nUsername: $userSS\n${passwordState}\nAccount state and stats\nBack" | /mnt/SDCARD/.tmp_update/script/shellect.sh -t "--== SCREENSCRAPER ACCOUNT ==--" -b "$FootValidate")
			
			case "$Mychoice" in
				*Username:\ *)
					ui_readline "Enter your ScreenScraper username." "username: " "$userSS" 1
					userSS=$(cat /tmp/readline.txt)
					userSS="${userSS// /}"  # removing spaces
					rm /tmp/readline.txt
					config=$(cat $ScraperConfigFile)
					config=$(echo "$config" | jq --arg user "$userSS" '.screenscraper_username = $user')
					echo "$config" > $ScraperConfigFile
					sync
					;;
				*Password:\ *)
					ui_readline "Enter your ScreenScraper password." "password: " "$passSS"
					passSS=$(cat /tmp/readline.txt)
					passSS="${passSS// /}"  # removing spaces
					rm /tmp/readline.txt
					config=$(cat $ScraperConfigFile)
					config=$(echo "$config" | jq --arg pass "$passSS" '.screenscraper_password = $pass')
					echo "$config" > $ScraperConfigFile
					sync
					;;
				*Screenscraper\ information*)
					Screenscraper_information
					;;
				*Account\ state\ and\ stats*)
					Screenscraper_accountState
					;;
				Back)
					Menu_Config 
					break
					;;
				*)
					false
					;;
			esac

        done

    clear
}


##########################################################################################

Menu_Config_BackgroundScraping()
{
    

    # Check if the configuration file exists
    if [ ! -f "$ScraperConfigFile" ]; then
      clear
      echo -e "Error: configuration file not found.\n"
      press_a "Press A to continue"
      exit 1
    fi
    
    clear
    echo -e "====================================================\n\n"
    echo -e "Background scraping allows you to use your\nMiyoo during scraping.\n\nYou may experience slowdowns,so choose \nnon-demanding emulators.\n\nHowever you will not see download in live if enabled.\n"
    echo -e "====================================================\n\n\n\n\n\n\n\n\n\n\n\n\n\n"
    press_a "Press A to continue"
    clear
    
    config=$(cat "$ScraperConfigFile")
    ScrapeInBackground=$(echo "$config" | jq -r '.ScrapeInBackground')
    
    
    	Mychoice=$( echo -e "No\nYes\nBack" | /mnt/SDCARD/.tmp_update/script/shellect.sh -t "--== BACKGROUND SCRAPING: $([ "$ScrapeInBackground" = "true" ] && echo ON || echo OFF) ==--" -b "$FootValidate")
        # TODO : add a new option to display the tail of the log to show what happens in background

        if [ "$Mychoice" = "Yes" ]; then
            ScrapeInBackground="true"
        elif [ "$Mychoice" = "No" ]; then
            ScrapeInBackground="false"
		elif [ "$Mychoice" = "Back" ]; then
			Menu_Config
			return
        fi

        config=$(cat $ScraperConfigFile)
        config=$(echo "$config" | jq --arg ScrapeInBackground "$ScrapeInBackground" '.ScrapeInBackground = $ScrapeInBackground')
        echo "$config" > $ScraperConfigFile
        sync
        Menu_Config
}


##########################################################################################

# Game Info media: what ScreenScraper also gets for Open MainUI's Game Info
# (scrap_screenscraper.sh, gi_*), a comma list in "ScreenscraperGameInfo".
GI_ITEMS="desc box2dfront box2dback box3d screenshot video manual"
GI_DEFAULT="desc,box2dfront,box2dback,box3d,screenshot"

gi_label() { # item
    case "$1" in
        desc) echo "Description, genre, rating" ;;
        box2dfront) echo "Box front (gallery)" ;;
        box2dback) echo "Box back" ;;
        box3d) echo "3D box" ;;
        screenshot) echo "Screenshots" ;;
        video) echo "Video (a few MB each)" ;;
        manual) echo "Manual PDF (often big)" ;;
    esac
}

# The list with one item switched on or off, in GI_ITEMS order ("none" when
# empty, so that the default does not come back).
gi_toggle() { # list, item
    gi_new=""
    for gi_i in $GI_ITEMS; do
        gi_on=false
        case ",$1," in *",$gi_i,"*) gi_on=true ;; esac
        [ "$gi_i" = "$2" ] && { [ "$gi_on" = true ] && gi_on=false || gi_on=true; }
        [ "$gi_on" = true ] && gi_new="${gi_new:+$gi_new,}$gi_i"
    done
    echo "${gi_new:-none}"
}

Menu_Config_GameInfo()
{
    if [ ! -f "$ScraperConfigFile" ]; then
      clear
      echo -e "Error: configuration file not found.\n"
      press_a "Press A to continue"
      exit 1
    fi

    clear
    echo -e "====================================================\n\n"
    echo -e "Besides the cover, Screenscraper can get what\nGame Info shows: description, boxes,\nscreenshots, video and manual. They go in\nRoms/<console>/media and gamelist.xml.\n\nVideos and manuals are big: they take time\nand space on the SD card.\n"
    echo -e "====================================================\n\n\n\n\n\n\n\n\n\n"
    press_a "Press A to continue"

    while true; do
        config=$(cat "$ScraperConfigFile")
        GameInfo=$(echo "$config" | jq -r '.ScreenscraperGameInfo // empty')
        [ -n "$GameInfo" ] || GameInfo=$GI_DEFAULT

        list=""
        for item in $GI_ITEMS; do
            case ",$GameInfo," in *",$item,"*) state="On" ;; *) state="Off" ;; esac
            list="$list$(gi_label "$item"): $state\n"
        done
        clear
        Mychoice=$( echo -e "${list}Back" | /mnt/SDCARD/.tmp_update/script/shellect.sh -t "--== GAME INFO MEDIA ==--" -b "$FootToggle")

        picked=""
        for item in $GI_ITEMS; do
            case "$Mychoice" in "$(gi_label "$item"):"*) picked=$item ;; esac
        done
        [ -n "$picked" ] || break

        GameInfo=$(gi_toggle "$GameInfo" "$picked")
        config=$(echo "$config" | jq --arg GameInfo "$GameInfo" '.ScreenscraperGameInfo = $GameInfo')
        echo "$config" > "$ScraperConfigFile"
        sync
    done
    Menu_Config
}


##########################################################################################


Menu_Config_MediaType()
{
    # Check if the configuration file exists
    if [ ! -f "$ScraperConfigFile" ]; then
      clear
      echo -e "Error: configuration file not found.\n"
      press_a "Press A to continue"
      exit 1
    fi


    # Display Welcome
    clear
    echo -e 
    echo -e "====================================================\n\n"
    echo -e " All the media types are not available on\n each scraper engine.\n\n"
    echo -e "	SS = Screenscraper" 
    echo -e "	LB = Launchbox" 
    echo -e "	RA = RetroArch\n\n"
  
    echo -e "====================================================\n\n\n\n\n\n\n\n\n\n\n\n\n\n"
	
    # retrieve current media settings
    config=$(cat "$ScraperConfigFile")
    RetroarchMediaType=$(echo "$config" | jq -r '.RetroarchMediaType')
    ScreenscraperMediaType=$(echo "$config" | jq -r '.ScreenscraperMediaType')
    LaunchBoxMediaType=$(echo "$config" | jq -r '.LaunchboxMediaType')
	
    press_a "Press A to continue"
    clear

    # Screenscreaper.fr
    # The sources beside each type: at the right of the row in the new UI
    # (prompt: after a tab), in brackets in the terminal. Spaces to line them
    # up did not, and the longest rows were cut.
    if [ -n "$SCRAPER_NATIVE" ]; then
        on=$(printf '\t') end=
    else
        on=" (" end=")"
    fi
    Option01="Box Art${on}SS, LB, RA${end}"
    Option02="Screenshot - Title Screen${on}SS, LB, RA${end}"
    Option03="Screenshot - In Game${on}SS, LB, RA${end}"
    Option04="Box Art - 3D${on}SS, LB${end}"
    Option05="Wheel${on}SS, LB${end}"
    Option06="Marquee${on}SS, LB${end}"
    Option07="Screenscraper Mix V1${on}SS${end}"
    Option08="Screenscraper Mix V2${on}SS${end}"
	Option09="Back"

    # The type set now: its name in the title, the cursor on it
    current=$ScreenscraperMediaType
    case $ScreenscraperMediaType in
        box-2D) number=1 ;;
        sstitle) number=2 ;;
        ss) number=3 ;;
        box-3D) number=4 ;;
        wheel) number=5 ;;
        screenmarqueesmall) number=6 ;;
        mixrbv1) number=7 ;;
        mixrbv2) number=8 ;;
        *) number= ;;
    esac
    if [ -n "$number" ]; then
        eval "current=\$Option0$number"
        current=${current%%"$on"*}
    fi

    Mychoice=$( echo -e "$Option01\n$Option02\n$Option03\n$Option04\n$Option05\n$Option06\n$Option07\n$Option08\n$Option09\n" | /mnt/SDCARD/.tmp_update/script/shellect.sh -s "${number:-1}" -t "--== Media type: $current ==--" -b "$FootValidate")
    
    [ "$Mychoice" = "$Option01" ]  && SSmediaType="box-2D"                 && LBmediaType="Box - Front"                      && RAmediaType="Named_Boxarts"  
    [ "$Mychoice" = "$Option02" ]  && SSmediaType="sstitle"                && LBmediaType="Screenshot - Game Title"          && RAmediaType="Named_Titles"  
    [ "$Mychoice" = "$Option03" ]  && SSmediaType="ss"                     && LBmediaType="Screenshot - Gameplay"            && RAmediaType="Named_Snaps"  
    [ "$Mychoice" = "$Option04" ]  && SSmediaType="box-3D"                 && LBmediaType="Box - 3D"                         && RAmediaType=""  
    [ "$Mychoice" = "$Option05" ]  && SSmediaType="wheel"                  && LBmediaType="Clear Logo"                       && RAmediaType=""  
    [ "$Mychoice" = "$Option06" ]  && SSmediaType="screenmarqueesmall"     && LBmediaType="Banner"                           && RAmediaType=""  
    [ "$Mychoice" = "$Option07" ]  && SSmediaType="mixrbv1"                && LBmediaType=""                                 && RAmediaType=""  
    [ "$Mychoice" = "$Option08" ]  && SSmediaType="mixrbv2"                && LBmediaType=""                                 && RAmediaType=""  
	[ "$Mychoice" = "$Option09" ]  && Menu_Config && return
					  
    clear


    config=$(cat $ScraperConfigFile)
    config=$(echo "$config" | jq --arg RAmediaType "$RAmediaType" '.RetroarchMediaType = $RAmediaType')
    config=$(echo "$config" | jq --arg LBmediaType "$LBmediaType" '.LaunchboxMediaType = $LBmediaType')
    config=$(echo "$config" | jq --arg SSmediaType "$SSmediaType" '.ScreenscraperMediaType = $SSmediaType')        
    echo "$config" > $ScraperConfigFile
    sync
    Menu_Config

}



##########################################################################################


Menu_RegionSelection()
{
    # Check if the configuration file exists
    if [ ! -f "$ScraperConfigFile" ]; then
      clear
      echo -e "Error: configuration file not found.\n"
      press_a "Press A to continue"
      exit 1
    fi

    # retrieve current media settings
    config=$(cat "$ScraperConfigFile")
    ScreenscraperRegion=$(echo "$config" | jq -r '.ScreenscraperRegion')


    # Display Welcome
    clear
    echo -e 
    echo -e "====================================================\n\n"
    echo -e " Select your country.\n\n"
    echo -e " If no media is found for your country code," 
    echo -e " other countries will be searched as fallback.\n" 
    echo -e "====================================================\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n"
    press_a "Press A to continue"
    clear


Option01="Australia (au)"
Option02="Brazil (br)"
Option03="Canada (ca)"
Option04="China (cn)"
Option05="Finland (fi)"
Option06="France (fr)"
Option07="Germany (de)"
Option08="Greece (gr)"
Option09="Italy (it)"
Option10="Japan (jp)"
Option11="Korea (kr)"
Option12="Netherlands (nl)"
Option13="Norway (no)"
Option14="Spain (sp)"
Option15="Sweden (se)"
Option16="United States (us)"
Option17="United Kingdom (uk)"
Option18="Back"

    Mychoice=$( echo -e "$Option01\n$Option02\n$Option03\n$Option04\n$Option05\n$Option06\n$Option07\n$Option08\n$Option09\n$Option10\n$Option11\n$Option12\n$Option13\n$Option14\n$Option15\n$Option16\n$Option17\n$Option18\n" \
	| /mnt/SDCARD/.tmp_update/script/shellect.sh -t "--== REGION: $(echo "$ScreenscraperRegion" | tr a-z A-Z) ==--" -b "$FootValidate") \
    
	SSregion=$(echo "$Mychoice" | sed -n 's/.*(\(.*\))/\1/p')
	LBregion=$(echo "$Mychoice" | sed -n 's/\(.*\) (.*)/\1/p')

	# exceptions :
	case "$Mychoice" in
	  "$Option12") LBregion="The Netherlands" ;;
	  "$Option18") Menu_Config; return; ;;
	esac
 clear

    config=$(cat $ScraperConfigFile)
    config=$(echo "$config" | jq --arg LBregion "$LBregion" '.LaunchboxRegion = $LBregion')
    config=$(echo "$config" | jq --arg SSregion "$SSregion" '.ScreenscraperRegion = $SSregion')        
    echo "$config" > $ScraperConfigFile
	sync    
    Menu_Config

}


##########################################################################################

Menu_Config_ScrapingSource()
{
    clear
    echo "Loading..."
    echo "==================================================="
    # The JSON file to modify
            
    # Read the content of the JSON file and convert it to a JSON string
    json=$(jq -c '.' "$ScraperConfigFile")
    
    
    # Recovering the values of variables
    Screenscraper_enabled=$(echo "$json" | jq -r '.Screenscraper_enabled')
    Launchbox_enabled=$(echo "$json" | jq -r '.Launchbox_enabled')
    Retroarch_enabled=$(echo "$json" | jq -r '.Retroarch_enabled')

    [ "$Screenscraper_enabled" = "true" ] && Screenscraper="[x] Screenscraper" || Screenscraper="[ ] Screenscraper"
    [ "$Launchbox_enabled" = "true" ] && Launchbox="[x] Launchbox" || Launchbox="[ ] Launchbox"
    [ "$Retroarch_enabled" = "true" ] && Retroarch="[x] RetroArch" || Retroarch="[ ] RetroArch"    
    
    while true; do
    
        Mychoice=$( echo -e "$Screenscraper\n$Launchbox\n$Retroarch\nBack" | /mnt/SDCARD/.tmp_update/script/shellect.sh -t "--== SCRAPING SOURCES ==--" -b "$FootValidate")
        
        [ "$Mychoice" = "[ ] Screenscraper" ] && Screenscraper="[x] Screenscraper"
        [ "$Mychoice" = "[x] Screenscraper" ] && Screenscraper="[ ] Screenscraper"
        [ "$Mychoice" = "[ ] Launchbox" ] && Launchbox="[x] Launchbox"
        [ "$Mychoice" = "[x] Launchbox" ] && Launchbox="[ ] Launchbox"
        [ "$Mychoice" = "[ ] RetroArch" ] && Retroarch="[x] RetroArch"
        [ "$Mychoice" = "[x] RetroArch" ] && Retroarch="[ ] RetroArch"

        [ "$Mychoice" = "Back" ] && break
    
    done
    
    [ "$Screenscraper" = "[x] Screenscraper" ] && Screenscraper_enabled="true" || Screenscraper_enabled="false"    
    [ "$Launchbox" = "[x] Launchbox" ] && Launchbox_enabled="true" || Launchbox_enabled="false"
    [ "$Retroarch" = "[x] RetroArch" ] && Retroarch_enabled="true" || Retroarch_enabled="false"
   

    # Modify the JSON string with the new variable values
    json=$(echo "$json" | jq --arg Screenscraper "$Screenscraper_enabled" --arg Launchbox "$Launchbox_enabled" --arg Retroarch "$Retroarch_enabled" '. + { Screenscraper_enabled: $Screenscraper, Launchbox_enabled: $Launchbox, Retroarch_enabled: $Retroarch }')

    # Rewrite the modified JSON content to the file
    #echo "$json"    # for debugging
    echo "$json" > "$ScraperConfigFile"
	sync
    #echo "$json" | jq '.' > "$ScraperConfigFile"
    
    Menu_Config

}


##########################################################################################


Launch_Scraping ()
{
    touch /tmp/stay_awake
    rm -f /tmp/scraper_script.sh
	
	if [ "$(ip r)" = "" ]; then 
		clear
		echo -e "You must be connected to Wi-Fi to use the scraper.\n"
		press_a "Press A to continue"
		exit
	fi

    # Check if the configuration file exists
    if [ ! -f "$ScraperConfigFile" ]; then
      clear
      echo -e "Error: configuration file not found.\n"
      press_a "Press A to continue"
      exit 1
    fi
    
    # Read the content of the configuration file
    config=$(cat "$ScraperConfigFile")
    
    # Get the values of the "Retroarch_enabled", "Screenscraper_enabled" and "Launchbox_enabled" keys
    Screenscraper_enabled=$(echo "$config" | jq -r '.Screenscraper_enabled')
    Launchbox_enabled=$(echo "$config" | jq -r '.Launchbox_enabled')
    Retroarch_enabled=$(echo "$config" | jq -r '.Retroarch_enabled')
    ScrapeInBackground=$(echo "$config" | jq -r '.ScrapeInBackground')
    MediaType=$(echo "$config" | jq -r '.MediaType')

    # All the roms of this console: the warning first ("Scrape current
    # rom" is one game)
    if [ "$onerom" != 1 ] &&
        ! Long_Scraping_Warning "SCRAPE ALL $(basename "$CurrentSystem") ROMS"; then
        exit
    fi
    
    
    [ "$onerom" = "1" ] && onerom="$romname" || onerom=""
    [ -n "$SCRAPER_NATIVE" ] && [ "$Screenscraper_enabled" = "true" ] && Native_Account_Question
    
    # Check the value of each variable and run the corresponding script if the value is "true"

    if [ "$Screenscraper_enabled" = "true" ]; then
        if [ "$ScrapeInBackground" = "true" ]; then
            echo "/mnt/SDCARD/.tmp_update/script/scraper/scrap_screenscraper.sh $CurrentSystem $(sh_quote "$onerom")" >> /tmp/scraper_script.sh
        else
            SCRAPER_NEXT=$(scraper_next_after screenscraper)
            run_scraper /mnt/SDCARD/.tmp_update/script/scraper/scrap_screenscraper.sh $CurrentSystem "$onerom"
        fi
    fi
    if [ -f "$romimage" ] && ! [ "$onerom" = "" ] ; then echo exiting $romimage; close_terminal; fi;  # exit if only one rom must be scraped and is already found

    if [ "$Launchbox_enabled" = "true" ]; then
        if [ "$ScrapeInBackground" = "true" ]; then
            echo "/mnt/SDCARD/.tmp_update/script/scraper/scrap_launchbox.sh $CurrentSystem $(sh_quote "$onerom")" >> /tmp/scraper_script.sh
        else
            SCRAPER_NEXT=$(scraper_next_after launchbox)
            run_scraper /mnt/SDCARD/.tmp_update/script/scraper/scrap_launchbox.sh $CurrentSystem "$onerom"
        fi
    fi
    if [ -f "$romimage" ] && ! [ "$onerom" = "" ] ; then  echo exiting $romimage ; close_terminal; fi;
    
    if [ "$Retroarch_enabled" = "true" ]; then
        if [ "$ScrapeInBackground" = "true" ]; then
            echo "/mnt/SDCARD/.tmp_update/script/scraper/scrap_retroarch.sh $CurrentSystem $(sh_quote "$onerom")" >> /tmp/scraper_script.sh
        else
            SCRAPER_NEXT=
            run_scraper /mnt/SDCARD/.tmp_update/script/scraper/scrap_retroarch.sh $CurrentSystem "$onerom"
        fi
    fi
    if [ -f "$romimage" ] && ! [ "$onerom" = "" ] ; then  echo exiting $romimage ; close_terminal; fi;

	rm -f /tmp/stay_awake
	close_terminal
}

##########################################################################################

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

##########################################################################################

# This game's media (zazzagone): its cover (Imgs), its Game Info media
# (media/<kind>, "-1", "-2"... screenshots included; for ScummVM and Ports
# in the folder of their games, rom_folders.sh) and its manual
# (Manuals), named after the ROM. Names are compared, not used as
# patterns: "[!]" and "*" in a ROM name match only themselves.
Game_Media_Files ()
{
    _gm_root="${ROMS_DIR:-/mnt/SDCARD/Roms}/$CurrentSystem" # ROMS_DIR: tests
    [ -n "$romNameNoExtension" ] || return 0
    for _gm_dir in "$_gm_root/Imgs" "$_gm_root/Manuals" "$_gm_root"/media/* "$_gm_root"/*/media/*; do
        [ -d "$_gm_dir" ] || continue
        for _gm_f in "$_gm_dir"/*; do
            [ -f "$_gm_f" ] || continue
            _gm_n=${_gm_f##*/}
            _gm_n=${_gm_n%.*}
            if [ "$_gm_n" = "$romNameNoExtension" ]; then
                echo "$_gm_f"
                continue
            fi
            _gm_s=${_gm_n#"$romNameNoExtension"-}
            [ "$_gm_s" != "$_gm_n" ] || continue
            case $_gm_s in
                '' | *[!0-9]*) ;;
                *) echo "$_gm_f" ;;
            esac
        done
    done
}

# For the main menu, quick: the names the scrapers write (cover .png, Game
# Info .png/.mp4/.pdf, manual .pdf), without listing whole folders, which
# can hold thousands of files. Game_Media_Files finds everything.
Game_Has_Media ()
{
    _gh_root="${ROMS_DIR:-/mnt/SDCARD/Roms}/$CurrentSystem" # ROMS_DIR: tests
    [ -n "$romNameNoExtension" ] || return 1
    [ -f "$_gh_root/Imgs/$romNameNoExtension.png" ] && return 0
    [ -f "$_gh_root/Manuals/$romNameNoExtension.pdf" ] && return 0
    for _gh_dir in "$_gh_root"/media/* "$_gh_root"/*/media/*; do
        [ -d "$_gh_dir" ] || continue
        for _gh_ext in png mp4 pdf; do
            [ -f "$_gh_dir/$romNameNoExtension.$_gh_ext" ] && return 0
        done
    done
    return 1
}

Delete_Game_Media ()
{
    list=/tmp/game_media_list
    Game_Media_Files > "$list"
    count=$(grep -c . "$list")
    clear
    if [ "$count" -eq 0 ]; then
        echo -e "No cover or media for\n$romNameNoExtension.\n"
        rm -f "$list"
        press_a "Press A to continue"
        Menu_Main
        return
    fi
    echo -e "$count files of $romNameNoExtension:\n"
    head -n 12 "$list" | sed "s|^${ROMS_DIR:-/mnt/SDCARD/Roms}/$CurrentSystem/||"
    [ "$count" -gt 12 ] && echo "... and $((count - 12)) more"
    echo
    press_a "Press A to continue"

    confirm=$( echo -e "Delete $count files\nCancel" | /mnt/SDCARD/.tmp_update/script/shellect.sh -t "--== COVER AND MEDIA ==--" -b "$FootValidate")
    clear
    if [ "$confirm" = "Delete $count files" ]; then
        deleted=0
        while IFS= read -r f; do
            rm -f "$f" && deleted=$((deleted + 1))
        done < "$list"
        sync
        echo -e "$deleted files deleted.\n"
        press_a "Press A to continue"
    fi
    rm -f "$list"
    Menu_Main
}


##########################################################################################

# Media of deleted games (clean_media.sh): what would go is listed first, with
# its size, and is deleted only after confirmation. $1: one console folder, or
# "all" for every console.
Clean_Media ()
{
    clean=/mnt/SDCARD/.tmp_update/script/scraper/clean_media.sh
    if [ "$1" = "all" ]; then
        scope="all consoles"
        set -- /mnt/SDCARD/Roms/*/
    else
        scope=$(basename "$1")
    fi
    clear
    ui_busy "Looking for media of deleted games ($scope)..."
    list=/tmp/clean_media_list
    sh "$clean" "$@" > "$list.all"
    ui_busy_end
    grep -v "^skip: " "$list.all" > "$list"
    # Consoles not checked: their games could not all be read (SD card error)
    unread=$(grep -c "^skip: .* (read error)$" "$list.all")
    rm -f "$list.all"
    count=$(grep -c . "$list")
    unread_note=
    [ "$unread" -gt 0 ] && unread_note="Consoles not checked (SD card read error): $unread\n"

    clear
    if [ "$count" -eq 0 ]; then
        echo -e "No media of deleted games found\n($scope).\n"
        [ -n "$unread_note" ] && echo -e "$unread_note"
        rm -f "$list"
        press_a "Press A to continue"
        Menu_Main
        return
    fi

    bytes=0
    while IFS= read -r f; do
        b=$(wc -c < "$f" 2> /dev/null)
        bytes=$((bytes + ${b:-0}))
    done < "$list"
    size=$(awk -v b="$bytes" 'BEGIN { printf "%.1f MB", b / 1048576 }')

    echo -e "$count files of deleted games ($size):\n"
    head -n 8 "$list" | sed 's|^/mnt/SDCARD/Roms/||'
    [ "$count" -gt 8 ] && echo "... and $((count - 8)) more"
    echo -e "\nCovers (Imgs), Game Info media and manuals\nof games no longer on the SD card.\n"
    [ -n "$unread_note" ] && echo -e "$unread_note"
    press_a "Press A to continue"

    confirm=$( echo -e "Delete $count files ($size)\nCancel" | /mnt/SDCARD/.tmp_update/script/shellect.sh -t "--== MEDIA OF DELETED GAMES ==--" -b "$FootValidate")
    clear
    if [ "$confirm" = "Delete $count files ($size)" ]; then
        ui_busy "Deleting..."
        deleted=$(sh "$clean" --delete "$@" | grep -vc "^skip: ")
        ui_busy_end
        clear
        echo -e "$deleted files deleted.\n"
        press_a "Press A to continue"
    fi
    rm -f "$list"
    Menu_Main
}


##########################################################################################

# One line per favorite game, "<console folder><TAB><ROM file name>", from
# favourite.json ($1, one JSON object per line); apps and other entries
# outside Roms are left out.
Favorites_List ()
{
    jq -r '.rompath // empty' "$1" 2> /dev/null |
        awk -F'/Roms/' 'NF > 1 { n = split($NF, p, "/"); if (n >= 2 && p[n] != "") print p[1] "\t" p[n] }'
}

# Before a batch (all favorites, all consoles): Wi-Fi, the configuration
# and the sources turned on, as Launch_Scraping checks them for one console.
Batch_Prepare ()
{
    touch /tmp/stay_awake
    rm -f /tmp/scraper_script.sh

    if [ "$(ip r)" = "" ]; then
        clear
        echo -e "You must be connected to Wi-Fi to use the scraper.\n"
        press_a "Press A to continue"
        exit
    fi
    if [ ! -f "$ScraperConfigFile" ]; then
        clear
        echo -e "Error: configuration file not found.\n"
        press_a "Press A to continue"
        exit 1
    fi
    config=$(cat "$ScraperConfigFile")
    Screenscraper_enabled=$(echo "$config" | jq -r '.Screenscraper_enabled')
    Launchbox_enabled=$(echo "$config" | jq -r '.Launchbox_enabled')
    Retroarch_enabled=$(echo "$config" | jq -r '.Retroarch_enabled')
    ScrapeInBackground=$(echo "$config" | jq -r '.ScrapeInBackground')
    sdir=/mnt/SDCARD/.tmp_update/script/scraper
    [ "$ScrapeInBackground" = "true" ] || speaker_off
}

# Scrapes every favorite game, each in its own console, with the sources
# turned on in Configuration (as "Scrape current rom" does for one game).
Scrape_Favorites ()
{
    fav=/mnt/SDCARD/Roms/favourite.json
    list=/tmp/scrape_favorites_list
    clear
    Favorites_List "$fav" > "$list"
    count=$(grep -c . "$list")
    if [ "$count" -eq 0 ]; then
        echo -e "No favorite games to scrape.\n"
        rm -f "$list"
        press_a "Press A to continue"
        Menu_Main
        return
    fi

    Batch_Prepare
    if ! Long_Scraping_Warning "SCRAPE ALL FAVORITES" "$count favorite games to scrape."; then
        rm -f "$list"
        exit
    fi
    Favorites_Loop() {
        # Each game's result (@@found...) from the scrapers; the total and
        # the item are this loop's (PROGRESS_UI would say them per game)
        [ -n "$SCRAPER_NATIVE" ] && export PROGRESS_RESULTS=1
        [ -n "$SCRAPER_NATIVE" ] && echo "@@total $count"
        [ -n "$SCRAPER_NATIVE" ] && scraper_tips
        n=0
        tab=$(printf '\t')
        # The list on fd 3: the scrapers read the keys on stdin.
        while IFS="$tab" read -r fsys from <&3; do
            n=$((n + 1))
            [ -n "$SCRAPER_NATIVE" ] && echo "@@item $n $from ($fsys)"
            fimage="/mnt/SDCARD/Roms/$fsys/Imgs/${from%.*}.png"
            # Shown by the scrapers under their title (they clear the screen)
            export SCRAPER_PROGRESS="=== Favorite $n/$count: $from ($fsys) ==="
            for src in screenscraper launchbox retroarch; do
                case $src in
                    screenscraper) [ "$Screenscraper_enabled" = "true" ] || continue ;;
                    launchbox) [ "$Launchbox_enabled" = "true" ] || continue ;;
                    retroarch) [ "$Retroarch_enabled" = "true" ] || continue ;;
                esac
                if [ "$ScrapeInBackground" = "true" ]; then
                    echo "$sdir/scrap_$src.sh $fsys $(sh_quote "$from")" >> /tmp/scraper_script.sh
                else
                    "$sdir/scrap_$src.sh" "$fsys" "$from"
                    # The account question once, not for every game
                    export SCRAPER_NO_ACCOUNT_PROMPT=1
                    # Cover found: the next sources are not needed for this game
                    [ -f "$fimage" ] && break
                fi
            done
        done 3< "$list"
    }
    if [ -n "$SCRAPER_NATIVE" ] && [ "$ScrapeInBackground" != "true" ]; then
        [ "$Screenscraper_enabled" = "true" ] && Native_Account_Question
        run_batch_progress Favorites Favorites_Loop
        rm -f "$list"
        close_terminal
    fi
    Favorites_Loop
    rm -f "$list"

    if [ "$ScrapeInBackground" != "true" ]; then
        echo -e "\n$count favorite games done.\n"
        press_a "Press A to exit"
    fi
    rm -f /tmp/stay_awake
    close_terminal
}


# The consoles the scraper knows (the names in scrap_screenscraper.sh's
# get_ssSystemID) that hold at least one game, one per line, from the Roms
# folder ($1).
Consoles_List ()
{
    known=$(sed -n '/^get_ssSystemID() {/,/^}/p' \
        "${SCRAPER_DIR:-/mnt/SDCARD/.tmp_update/script/scraper}/scrap_screenscraper.sh" |
        sed -n 's/^ *\([A-Za-z0-9_]*\)).*/\1/p')
    for cdir in "$1"/*/; do
        [ -d "$cdir" ] || continue
        csys=$(basename "$cdir")
        # A whole line of the list (not grep -xF: a substring search in
        # BusyBox 1.20.2)
        case "
$known
" in
            *"
$csys
"*) ;;
            *) continue ;;
        esac
        find "$cdir" -maxdepth 2 -type f ! -name '.*' ! -name '*.xml' \
            ! -name '*.xml.*' ! -name '*.db' ! -name '*.cfg' ! -name '*.miyoocmd' \
            ! -name '*.json' ! -path '*/Imgs/*' ! -path '*/media/*' ! -path '*/.*/*' 2> /dev/null |
            grep -q . && echo "$csys"
    done
}

# Scrapes every console with games, one after the other, with the sources
# turned on in Configuration (as "Scrape all ... roms" does for one).
Scrape_All_Consoles ()
{
    list=/tmp/scrape_consoles_list
    clear
    ui_busy "Looking for consoles with games..."
    Consoles_List /mnt/SDCARD/Roms > "$list"
    ui_busy_end
    count=$(grep -c . "$list")
    clear
    if [ "$count" -eq 0 ]; then
        echo -e "No consoles with games to scrape.\n"
        rm -f "$list"
        press_a "Press A to continue"
        Menu_Main
        return
    fi

    Batch_Prepare
    # The warning is the confirmation ("may take hours" there)
    if ! Long_Scraping_Warning "SCRAPE ALL CONSOLES" "$count consoles to scrape: this may take hours."; then
        rm -f "$list"
        exit
    fi
    clear
    Consoles_Loop() {
        [ -n "$SCRAPER_NATIVE" ] && echo "@@total $count"
        [ -n "$SCRAPER_NATIVE" ] && scraper_tips
        n=0
        # The list on fd 3: the scrapers read the keys on stdin.
        while read -r csys <&3; do
            n=$((n + 1))
            [ -n "$SCRAPER_NATIVE" ] && echo "@@item $n $csys"
            # Shown by the scrapers under their title (they clear the screen)
            export SCRAPER_PROGRESS="=== Console $n/$count: $csys ==="
            for src in screenscraper launchbox retroarch; do
                case $src in
                    screenscraper) [ "$Screenscraper_enabled" = "true" ] || continue ;;
                    launchbox) [ "$Launchbox_enabled" = "true" ] || continue ;;
                    retroarch) [ "$Retroarch_enabled" = "true" ] || continue ;;
                esac
                if [ "$ScrapeInBackground" = "true" ]; then
                    echo "$sdir/scrap_$src.sh $csys \"\"" >> /tmp/scraper_script.sh
                else
                    "$sdir/scrap_$src.sh" "$csys" ""
                    # The account question once, not for every console
                    export SCRAPER_NO_ACCOUNT_PROMPT=1
                fi
            done
        done 3< "$list"
    }
    if [ -n "$SCRAPER_NATIVE" ] && [ "$ScrapeInBackground" != "true" ]; then
        [ "$Screenscraper_enabled" = "true" ] && Native_Account_Question
        run_batch_progress "All consoles" Consoles_Loop
        rm -f "$list"
        close_terminal
    fi
    Consoles_Loop
    rm -f "$list"

    if [ "$ScrapeInBackground" != "true" ]; then
        echo -e "\n$count consoles done.\n"
        press_a "Press A to exit"
    fi
    rm -f /tmp/stay_awake
    close_terminal
}


##########################################################################################

Menu_Main ()

{
clear
Option1="Scrape all $(basename "$CurrentSystem") roms"
Option2="Scrape current rom: $romname"
# Only when the game has a cover or other media
Game_Has_Media && Option3="Delete cover and media: $romNameNoExtension" || Option3=""
Option4="Configuration"
Option5="Exit"
Option6="Delete media of deleted games: $(basename "$CurrentSystem")"
# Opened from the Favorites tab (game_list_options.sh: glo_tab 2): the
# favorites are the list this game is in.
[ "$glo_tab" = 2 ] && Option8="Scrape all favorites" || Option8=""

# This game and its list only (zazzagone). The long jobs over many games
# (all favorites, all consoles, media of all consoles) are in
# Configuration. "Delete cover and media" only with some: an empty item
# matched an empty choice (MENU).
clear
Mychoice=$(
    {
        echo "$Option2"
        [ -n "$Option3" ] && echo "$Option3"
        echo "$Option1"
        [ -n "$Option8" ] && echo "$Option8"
        echo "$Option6"
        echo "$Option4"
        echo "$Option5"
    } | /mnt/SDCARD/.tmp_update/script/shellect.sh -t "--== MAIN MENU ==--" -b "$FootValidate"
)

# One case: the menus called here set Option* and Mychoice too.
case "$Mychoice" in
    "") ;;
    "$Option1") (onerom=0; Launch_Scraping;) ;;
    "$Option2") (onerom=1; Launch_Scraping;) ;;
    "$Option3") Delete_Game_Media ;;
    "$Option8") Scrape_Favorites ;;
    "$Option6") Clean_Media "/mnt/SDCARD/Roms/$CurrentSystem" ;;
    "$Option4") Menu_Config ;;
    "$Option5") exit ;;
esac


}


/mnt/SDCARD/.tmp_update/script/scraper/config_repair.sh &
Menu_Main

