#!/bin/sh
# BIOS check (Tweaks > Advanced > Diagnostics): which BIOS files the consoles
# with games on the card need and do not have, and where each one goes.
#
# For each console in Emu and RApp that has games: its core (the rule of
# game_list_options.sh), then the BIOS files that core's .info lists
# (firmwareN_path, firmwareN_opt) and the md5 sums in its notes, with
# console_rules for the consoles a core's list does not describe. Nothing
# is downloaded, moved or deleted.
#
# BIOS_CHECK_SD, BIOS_CHECK_ROWS and BIOS_CHECK_NO_MAIN are for the host
# tests (test/test_scripts.sh).

SD=${BIOS_CHECK_SD:-/mnt/SDCARD}
sysdir=$SD/.tmp_update
radir=$SD/RetroArch/.retroarch
BIOS_DIR=$SD/BIOS
# For Tweaks, one finding per line: kind, label, status and note, separated
# by tabs. "\n" in the note is a line break. Its dialog joins a single one:
# the parts of a note are paragraphs ("\n\n"), or come after a ":".
ROWS=${BIOS_CHECK_ROWS:-/tmp/bios_check.rows}
WORK=/tmp/bios_check.$$
# Given to awk as it is (-F "$TAB"): the firmware's BusyBox 1.20.2 awk takes
# -F '\t' as the letter t
TAB=$(printf '\t')

# What a core's .info cannot say, because the core runs several machines:
# a file it calls optional that one console cannot do without (the disk
# system's BIOS in a NES core), or one it requires that only another of its
# machines uses (O2EM). The files are the ones on the console's page in the
# documentation (website/docs/04-emulators).
#
# Rom folder and core ("*": any), then:
#   need  the console needs one of these files (separated by "|")
#   want  games start without them, some need one
#   free  the core's .info requires these, this console does not
# "roms" after the files: they are also looked for with the games. A name
# ending in "/" is a folder.
#
# gpSP's .info requires gba_bios.bin, but the core starts the games on its
# built-in BIOS without it ("Could not load BIOS image file, using built-in
# BIOS"), which some games do not run well on.
#
# The Amiga cores' .info files require four Kickstarts, but each Amiga model
# uses one, and PUAE and UAE4ARM start the games on their built-in AROS
# Kickstart when it is not there ("No Kickstart file found - add for better
# compatibility"), less compatible. The CD32 has no such replacement.
console_rules() {
    cat << 'EOF'
* gpsp want gba_bios.bin
EIGHTHUNDRED atari800 free 5200.rom
FDS * need disksys.rom
SEGACD * need bios_CD_U.bin|bios_CD_E.bin|bios_CD_J.bin
PCECD * need syscard3.pce
NEOGEO * need neogeo.zip roms
NEOCD * need neocd/000-lo.lo|neocd/ng-lo.rom
NEOCD * need neocd/neocd_f.rom|neocd/neocd.bin|neocd/uni-bioscd.rom|neocd/neocd_sf.rom|neocd/front-sp1.bin|neocd/neocd_t.rom|neocd/neocd_st.rom|neocd/top-sp1.bin|neocd/neocd_z.rom|neocd/neocd_sz.rom
SATELLAVIEW * need BS-X.bin
SUFAMI * need STBIOS.bin
SGB * need sgb_bios.bin
ODYSSEY o2em need o2rom.bin
ODYSSEY o2em free c52.bin|g7400.bin|jopac.bin
VIDEOPAC o2em need o2rom.bin
VIDEOPAC o2em need g7400.bin
VIDEOPAC o2em free c52.bin|jopac.bin
MSX bluemsx need Machines/
MSX bluemsx need Databases/
COLECO bluemsx need Machines/
COLECO bluemsx need Databases/
PANASONIC opera need panafz1.bin|panafz10.bin|panafz10-norsa.bin|panafz10e-anvil.bin|panafz10e-anvil-norsa.bin|panafz1j.bin|panafz1j-norsa.bin|goldstar.bin|sanyotry.bin|3do_arcade_saot.bin
PS pcsx_rearmed want PSXONPSP660.bin|scph101.bin|scph7001.bin|scph5501.bin|scph1001.bin|scph5500.bin|scph5502.bin
AMIGA * want kick34005.A500|kick37175.A500|kick40063.A600|kick40068.A1200
AMIGA uae4arm free kick40060.CD32|kick40060.CD32.ext
AMIGACD uae4arm free kick34005.A500|kick40063.A600|kick40068.A1200
EOF
}

# The label, the rom folder and the extension list of a console's
# config.json, one per line (empty when not there). Not jq: starting it for
# each console takes seconds on the console.
console_config() { # config.json
    awk '
        function value(key,    i, s, j) {
            i = index($0, "\"" key "\"")
            if (!i)
                return 0
            s = substr($0, i + length(key) + 2)
            if (s !~ /^[ \t]*:[ \t]*"/)
                return 0
            sub(/^[ \t]*:[ \t]*"/, "", s)
            j = index(s, "\"")
            if (!j)
                return 0
            found[key] = substr(s, 1, j - 1)
            return 1
        }
        {
            sub(/\r$/, "")
            if (!("label" in found)) value("label")
            if (!("rompath" in found)) value("rompath")
            if (!("extlist" in found)) value("extlist")
        }
        END {
            print found["label"]
            print found["rompath"]
            print found["extlist"]
        }' "$1" 2> /dev/null
}

# Is there a game in a console's rom folder, at any depth (Roms/PS/Collection/
# Crash/)? Only files with one of the console's extensions ("gba|zip|7z")
# count, so the game list, its cache and the manuals do not. A console
# without that list: any file but the game list (.xml), its cache (.db).
# Never the box art (Imgs) nor hidden files and folders, nor what packages
# put in the rom folders, as all_games.sh leaves out. The search ends at the
# first game.
has_games() { # rom folder, extensions
    [ -d "$1" ] || return 1
    find "$1" -type f 2> /dev/null | HG_EXT=$2 HG_TOP=$1 awk '
        BEGIN {
            n = split(tolower(ENVIRON["HG_EXT"]), ext, "|")
            for (i = 1; i <= n; i++)
                if (ext[i] != "") {
                    wanted[ext[i]] = 1
                    any = 1
                }
            top = length(ENVIRON["HG_TOP"]) + 2
        }
        {
            path = substr($0, top)
            if (path ~ /(^|\/)\./ || path ~ /(^|\/)Imgs\//)
                next
            name = tolower(path)
            sub(/.*\//, "", name)
            # What packages put there: Onion shortcuts and commands (~),
            # .miyoocmd rows and the scraper markers (.notfound)
            if (name ~ /^~/ || name ~ /\.(miyoocmd|notfound)$/)
                next
            if (any ? match(name, /\.[^.]*$/) && (substr(name, RSTART + 1) in wanted) : name !~ /\.(xml|db)$/) {
                found = 1
                exit
            }
        }
        END { exit !found }'
}

# The core a launcher starts ("gpsp_libretro"), or nothing for an emulator
# of its own: as get_core_info in game_list_options.sh reads it, with the
# core chosen for the whole console (Game core > All games) in its place
# while that one is installed.
launcher_core() { # launch.sh, console folder
    _lc_core=$(awk '
        named == "" && /default_core=/ {
            s = $0
            sub(/.*default_core=/, "", s)
            gsub(/[ \t\r"]/, "", s)
            if (s != "")
                named = s "_libretro"
        }
        path == "" {
            i = index($0, ".retroarch/cores/")
            if (i) {
                s = substr($0, i + 17)
                j = index(s, ".so")
                if (j > 1)
                    path = substr(s, 1, j - 1)
            }
        }
        END { print named != "" ? named : path }' "$1" 2> /dev/null)
    _lc_key=${2#"$SD"/}
    _lc_key=$(printf '%s' "${_lc_key%/}" | tr '/' '-')
    if [ -f "$sysdir/config/system_cores/$_lc_key" ]; then
        _lc_system=$(head -n 1 "$sysdir/config/system_cores/$_lc_key" | tr -d ' \r\n')
        if [ -n "$_lc_system" ] && [ -f "$radir/cores/$_lc_system.so" ]; then
            _lc_core=$_lc_system
        fi
    fi
    printf '%s\n' "$_lc_core"
}

# What a core's .info says: on the first line the core's short name ("gpSP"
# of display_name = "Nintendo - Game Boy Advance (gpSP)"), then one line for
# each BIOS file: its path in the BIOS folder, 1 when it is required, the
# path in lower case (the FAT card does not tell them apart), and the md5
# sums the notes give for it ("(!) gba_bios.bin (md5): a860..."), separated
# by commas.
core_firmware() { # .info file
    awk '
        function quoted(    v) {
            v = $0
            sub(/^[^"]*"/, "", v)
            sub(/"[^"]*$/, "", v)
            return v
        }
        { sub(/\r$/, "") }
        /^notes[ \t]*=/ {
            k = split(quoted(), part, "|")
            for (i = 1; i <= k; i++) {
                j = index(part[i], " (md5):")
                if (substr(part[i], 1, 4) != "(!) " || !j)
                    continue
                name = substr(part[i], 5, j - 5)
                gsub(/^ +| +$/, "", name)
                sum = tolower(substr(part[i], j + 7))
                if (!match(sum, /[0-9a-f]+/) || RLENGTH != 32)
                    continue
                sum = substr(sum, RSTART, 32)
                sums[name] = (name in sums) ? sums[name] "," sum : sum
            }
        }
        /^display_name[ \t]*=/ {
            # The last " (...)": not the "(M)" of "BK-0010/BK-0011(M)"
            title = quoted()
            if (title ~ /\)$/) {
                i = 0
                for (k = 1; k < length(title); k++)
                    if (substr(title, k, 2) == " (")
                        i = k
                if (i)
                    title = substr(title, i + 2, length(title) - i - 2)
            }
        }
        /^firmware[0-9]+_path[ \t]*=/ || /^firmware[0-9]+_opt[ \t]*=/ {
            n = $0
            sub(/^firmware/, "", n)
            sub(/_.*/, "", n)
            n += 0
            if ($0 ~ /^firmware[0-9]+_path/) {
                path[n] = quoted()
                if (n > last)
                    last = n
            } else
                optional[n] = (quoted() == "true")
        }
        END {
            print title
            for (n = 0; n <= last; n++) {
                if (path[n] == "")
                    continue
                name = path[n]
                if (!(name in sums))
                    sub(/.*\//, "", name)
                print path[n] "\t" (optional[n] ? 0 : 1) "\t" tolower(path[n]) "\t" sums[name]
            }
        }' "$1"
}

# Is a file another copy than the ones of these md5 sums?
other_copy() { # file, sums
    [ -n "$2" ] && [ -n "$md5_tool" ] && [ -f "$1" ] || return 1
    _oc_sum=$(md5sum < "$1" 2> /dev/null)
    _oc_sum=${_oc_sum%% *}
    [ -n "$_oc_sum" ] || return 1
    case ",$2," in
        *",$_oc_sum,"*) return 1 ;;
    esac
    return 0
}

# The folder a BIOS file goes in ("BIOS/keropi" for keropi/iplrom.dat).
bios_folder() { # path in the BIOS folder
    case "$1" in
        */?*) printf 'BIOS/%s\n' "${1%/*}" ;;
        *) echo BIOS ;;
    esac
}

finding() { # kind, file or group, folder
    printf '%s\t%s\t%s\t%s\t%s\n' "$1" "$_cc_label" "$_cc_title" "$2" "$3" >> "$WORK/findings"
}

# A console's findings, one per line in $WORK/findings: kind (missing,
# different, wanted, optional, ok), the console's label, its core's short
# name, the file (for a rule not met, its files separated by "|"), and the
# folder the file goes in.
check_console() { # console folder
    _cc_dir=$1
    # Hidden in Manage consoles: not checked, as All games leaves it out
    grep -q '"hide"[[:space:]]*:[[:space:]]*\(true\|[1-9]\)' "$_cc_dir/config.json" && return 0
    {
        read -r _cc_label
        read -r _cc_rompath
        read -r _cc_ext
    } << EOF
$(console_config "$_cc_dir/config.json")
EOF
    [ -n "$_cc_rompath" ] || return 0
    [ -n "$_cc_label" ] || _cc_label=${_cc_dir##*/}
    _cc_roms=$_cc_dir/$_cc_rompath
    _cc_folder=${_cc_rompath%/}
    _cc_folder=${_cc_folder##*/}
    if ! has_games "$_cc_roms" "$_cc_ext"; then
        printf 'games\t%s\n' "$_cc_label" >> "$WORK/skipped"
        return 0
    fi

    _cc_core=$(launcher_core "$_cc_dir/launch.sh" "$_cc_dir")
    if [ -z "$_cc_core" ]; then
        printf 'core\t%s\n' "$_cc_label" >> "$WORK/skipped"
        return 0
    fi

    # The rules for this console: kind, files, the files in lower case,
    # "roms" (last: read joins empty fields between tabs)
    CR_FOLDER=$_cc_folder CR_CORE=${_cc_core%_libretro} awk '
        ($1 == "*" || $1 == ENVIRON["CR_FOLDER"]) && ($2 == "*" || $2 == ENVIRON["CR_CORE"]) {
            print $3 "\t" $4 "\t" tolower($4) "\t" $5
        }' "$WORK/rules" > "$WORK/console_rules"
    _cc_ruled='|'
    _cc_free='|'
    while IFS=$TAB read -r _cc_rule _cc_group _cc_lower _cc_flag; do
        case "$_cc_rule" in
            free) _cc_free="$_cc_free$_cc_lower|" ;;
            *) _cc_ruled="$_cc_ruled$_cc_lower|" ;;
        esac
    done < "$WORK/console_rules"

    if [ -f "$radir/cores/$_cc_core.info" ]; then
        core_firmware "$radir/cores/$_cc_core.info" > "$WORK/firmware"
    elif [ -s "$WORK/console_rules" ]; then
        echo > "$WORK/firmware"
    else
        printf 'list\t%s\n' "$_cc_label (${_cc_core%_libretro})" >> "$WORK/skipped"
        return 0
    fi

    # The core's list, but for the files a rule speaks of
    : > "$WORK/sums"
    {
        read -r _cc_title
        [ -n "$_cc_title" ] || _cc_title=${_cc_core%_libretro}
        while IFS=$TAB read -r _cc_path _cc_required _cc_lower _cc_sums; do
            case "$_cc_ruled" in
                *"|$_cc_lower|"*)
                    printf '%s\t%s\n' "$_cc_lower" "$_cc_sums" >> "$WORK/sums"
                    continue
                    ;;
            esac
            case "$_cc_free" in
                *"|$_cc_lower|"*) _cc_required=0 ;;
            esac
            if [ ! -e "$BIOS_DIR/$_cc_path" ]; then
                _cc_kind=optional
                [ "$_cc_required" = 1 ] && _cc_kind=missing
            elif other_copy "$BIOS_DIR/$_cc_path" "$_cc_sums"; then
                _cc_kind=different
            else
                _cc_kind=ok
            fi
            finding "$_cc_kind" "$_cc_path" "$(bios_folder "$_cc_path")"
        done
    } < "$WORK/firmware"

    # The rules: the first of a rule's files that is there
    while IFS=$TAB read -r _cc_rule _cc_group _cc_lower _cc_flag; do
        [ "$_cc_rule" = free ] && continue
        _cc_where=$(bios_folder "${_cc_group%%"|"*}")
        [ "$_cc_flag" = roms ] && _cc_where="$_cc_where or Roms/$_cc_folder"
        _cc_found=
        _cc_rest=$_cc_group
        while [ -n "$_cc_rest" ]; do
            _cc_path=${_cc_rest%%"|"*}
            case "$_cc_rest" in
                *"|"*) _cc_rest=${_cc_rest#*"|"} ;;
                *) _cc_rest= ;;
            esac
            if [ -e "$BIOS_DIR/$_cc_path" ]; then
                _cc_found=$BIOS_DIR/$_cc_path
            elif [ "$_cc_flag" = roms ] && [ -e "$_cc_roms/${_cc_path##*/}" ]; then
                _cc_found=$_cc_roms/${_cc_path##*/}
            else
                continue
            fi
            break
        done
        if [ -z "$_cc_found" ]; then
            _cc_kind=missing
            [ "$_cc_rule" = want ] && _cc_kind=wanted
            finding "$_cc_kind" "$_cc_group" "$_cc_where"
            continue
        fi
        _cc_sums=$(CS_PATH=$_cc_path awk -F "$TAB" '$1 == tolower(ENVIRON["CS_PATH"]) { print $2 }' "$WORK/sums")
        _cc_kind=ok
        other_copy "$_cc_found" "$_cc_sums" && _cc_kind=different
        finding "$_cc_kind" "$_cc_path" "$_cc_where"
    done < "$WORK/console_rules"
}

# The findings as rows for Tweaks: the missing files first, then the
# different copies, the files some games need, and one row for each
# console's optional files. A file several consoles ask for gets one row,
# and so do consoles on one core that lack the same optional files. Last, a
# row for the consoles with games that were not checked. A note fits
# Tweaks' own (STR_MAX). The sum of it all ("2 missing, 1 optional") goes in
# $WORK/summary.
write_rows() {
    BC_SUMMARY=$WORK/summary BC_SKIPPED=$WORK/skipped awk -F "$TAB" '
        function where(folder) {
            return (folder == "BIOS" ? "the BIOS folder" : folder) " on the SD card."
        }
        # "a, b, c" in at most room characters: "..." for what is left out
        function fit(list, room,    n, part, i, out, longer) {
            n = split(list, part, ", ")
            out = ""
            for (i = 1; i <= n; i++) {
                longer = (out == "" ? "" : out ", ") part[i]
                if (length(longer) + (i < n ? 5 : 0) > room)
                    return (out == "" ? "" : out ", ") "..."
                out = longer
            }
            return out
        }
        # The length of a text on the screen: "\n" is one character
        function shown(text,    t) {
            t = text
            return length(text) - gsub(/\\n/, "", t)
        }
        function add(list, item) {
            if (index(", " list ", ", ", " item ", "))
                return list
            return (list == "" ? "" : list ", ") item
        }
        # The names of "a|dir/b|c/": "a, b, c"
        function names(group,    n, part, i, out) {
            n = split(group, part, "|")
            out = ""
            for (i = 1; i <= n; i++) {
                sub(/\/$/, "", part[i])
                sub(/.*\//, "", part[i])
                out = (out == "" ? "" : out ", ") part[i]
            }
            return out
        }
        # The note of a row about files: who uses them, a remark, the files
        # when any of several will do, and where to copy one, each in a
        # paragraph. At most 255 characters: the lists are cut to fit, the
        # consoles first.
        function about(head, users, remark, group, folder,    tail, list, room) {
            tail = "\\n\\nCopy " (group ~ /\/$/ ? "the folder" : "it") " to " where(folder)
            list = names(group)
            if (list !~ /, /)
                list = ""
            room = 255 - shown(head remark tail)
            if (list != "")
                room -= shown("\\n\\nOne of: ")
            users = fit(users, list == "" ? room : (room > 180 ? 90 : int(room / 2)))
            if (list != "")
                list = "\\n\\nOne of: " fit(list, room - length(users))
            return head users remark list tail
        }
        # The consoles that have games but were not checked: no RetroArch
        # core found in the launcher, or a core without a list of BIOS files
        FILENAME == ENVIRON["BC_SKIPPED"] {
            if ($1 == "core")
                no_core = add(no_core, $2)
            else if ($1 == "list")
                no_list = add(no_list, $2)
            else
                next
            unchecked++
            next
        }
        # A file is the same in any case: the FAT card does not tell
        # PSXONPSP660.bin from psxonpsp660.bin. The row is named as the
        # first console wrote it.
        $1 == "missing" || $1 == "different" || $1 == "wanted" {
            key = $1 SUBSEP tolower($4)
            if (!(key in users)) {
                file[$1, ++count[$1]] = $4
                place[key] = $5
            }
            users[key] = add(users[key], $2 " (" $3 ")")
        }
        $1 == "optional" {
            key = $2 SUBSEP $3
            if (!(key in lacks)) {
                console[++consoles] = key
                label[key] = $2
                core[key] = $3
            }
            lacks[key] = add(lacks[key], $4)
            lacking[key]++
            if (!(tolower($4) in optional_file)) {
                optional_file[tolower($4)] = 1
                count["optional"]++
            }
        }
        function sum_of(kind, one, many,    n) {
            n = count[kind] + 0
            if (n)
                summary = (summary == "" ? "" : summary ", ") n " " (n == 1 ? one : many)
        }
        function rows_of(kind, status, head, remark,    i, key, name) {
            for (i = 1; i <= count[kind]; i++) {
                key = kind SUBSEP tolower(file[kind, i])
                name = names(file[kind, i])
                sub(/, .*/, "", name)
                print kind "\t" name "\t" status "\t" about(head, users[key], remark, file[kind, i], place[key])
                rows++
            }
        }
        END {
            rows_of("missing", "missing", "Needed by: ", "")
            for (i = 1; i <= count["different"]; i++) {
                key = "different" SUBSEP tolower(file["different", i])
                head = "Used by: "
                tail = "\\n\\nNot the copy the core expects (md5). It may still work."
                print "different\t" names(file["different", i]) "\tdifferent copy\t" head fit(users[key], 255 - shown(head tail)) tail
                rows++
            }
            rows_of("wanted", "may be needed", "Used by: ", "\\n\\nGames start without it, some need it.")
            for (i = 1; i <= consoles; i++) {
                key = console[i]
                group = core[key] SUBSEP lacks[key]
                if (!(group in labels)) {
                    groups[++ngroups] = group
                    files[group] = lacks[key]
                    title[group] = core[key]
                    number[group] = lacking[key]
                }
                labels[group] = add(labels[group], label[key])
            }
            for (i = 1; i <= ngroups; i++) {
                group = groups[i]
                # The label has to fit beside the status: past two or three
                # consoles, the first and how many more
                name = labels[group]
                more = gsub(/, /, ", ", name)
                if (more && length(name) > 24)
                    name = substr(name, 1, index(name, ", ") - 1) " +" more
                head = fit(labels[group], 100) ": optional for the core, not found:\\n"
                print "optional\t" name " (" title[group] ")\t" number[group] " optional\t" head fit(files[group], 255 - shown(head))
                rows++
            }
            # Nothing to say about the consoles checked: "No BIOS file is
            # missing" only when that is all of them
            nothing = unchecked ? "Checked consoles: none missing" : "No BIOS file is missing"
            if (!rows)
                print "ok\t" nothing "\t\tThe consoles " (unchecked ? "checked" : "with games") " have the BIOS files their cores require."
            if (unchecked) {
                tail = "\\n\\nThe whole report is in BIOS/bios_check.txt on the SD card."
                head_core = "No RetroArch core found: "
                head_list = "The core has no list of BIOS files: "
                room = 255 - shown(tail)
                if (no_core != "")
                    room -= shown(head_core)
                if (no_list != "")
                    room -= shown(head_list)
                if (no_core != "" && no_list != "") {
                    room -= shown("\\n\\n")
                    no_core = fit(no_core, int(room / 2))
                    no_list = fit(no_list, room - length(no_core))
                    note = head_core no_core "\\n\\n" head_list no_list
                } else if (no_core != "")
                    note = head_core fit(no_core, room)
                else
                    note = head_list fit(no_list, room)
                print "unchecked\tNot checked\t" unchecked " console" (unchecked == 1 ? "" : "s") "\t" note tail
            }
            sum_of("missing", "missing", "missing")
            sum_of("different", "different copy", "different copies")
            sum_of("wanted", "may be needed", "may be needed")
            sum_of("optional", "optional", "optional")
            if (summary == "")
                summary = nothing
            if (unchecked)
                summary = summary ", " unchecked " console" (unchecked == 1 ? "" : "s") " not checked"
            print summary > ENVIRON["BC_SUMMARY"]
        }' "$WORK/skipped" "$WORK/findings"
}

# The same in full, to read on a computer: each console's files, also the
# ones that are there, and the consoles that were not checked.
write_report() {
    echo "BIOS check"
    cat "$WORK/summary"
    echo "The files go in the BIOS folder of the SD card, unless a line names another."
    awk -F "$TAB" '
        {
            console = $2 " (" $3 ")"
            if (console != last) {
                print ""
                print console
                last = console
            }
            files = $4
            if (files ~ /\|/) {
                gsub(/\|/, ", ", files)
                files = "one of: " files
            }
            if ($5 ~ / or /)
                files = files " (" $5 ")"
            printf "  %-10s %s\n", ($1 == "wanted" ? "may need" : $1), files
        }' "$WORK/findings"
    [ -s "$WORK/skipped" ] || return 0
    echo
    echo "Not checked:"
    awk -F "$TAB" '
        $1 == "core" { print "  " $2 ": its own emulator, not a RetroArch core" }
        $1 == "list" { print "  " $2 ": the core has no list of BIOS files" }
        $1 == "games" { empty = (empty == "" ? "" : empty ", ") $2 }
        END {
            if (empty != "")
                print "  No games: " empty
        }' "$WORK/skipped"
}

bios_check() {
    rm -rf "$WORK"
    mkdir -p "$WORK" || return 1
    : > "$WORK/findings"
    : > "$WORK/skipped"
    console_rules > "$WORK/rules"
    # Without md5sum the copies are not compared
    md5_tool=$(command -v md5sum)
    for _bc_console in "$SD"/Emu/*/ "$SD"/RApp/*/; do
        [ -f "${_bc_console}config.json" ] || continue
        check_console "${_bc_console%/}"
    done
    write_rows > "$ROWS.tmp" && mv -f "$ROWS.tmp" "$ROWS"
    _bc_rc=$?
    if [ $_bc_rc -eq 0 ]; then
        cat "$WORK/summary"
        # The report is a help, not the result: a card that cannot be
        # written still gets its rows
        mkdir -p "$BIOS_DIR" 2> /dev/null
        # Through a .tmp: one cut short does not replace the last whole one
        if write_report > "$BIOS_DIR/bios_check.txt.tmp" 2> /dev/null; then
            mv -f "$BIOS_DIR/bios_check.txt.tmp" "$BIOS_DIR/bios_check.txt" 2> /dev/null
        else
            rm -f "$BIOS_DIR/bios_check.txt.tmp"
        fi
    fi
    rm -rf "$WORK"
    return $_bc_rc
}

[ -n "$BIOS_CHECK_NO_MAIN" ] || bios_check
