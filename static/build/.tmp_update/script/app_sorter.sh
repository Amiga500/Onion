# Apps left in App.temp go back to App: by a sort cut short (power cut),
# or one whose move back failed. They were gone from the menu, or deleted
# with App.temp.
restore_left_over() {
    for dir in /mnt/SDCARD/App.temp/*/; do
        [ -d "$dir" ] || continue
        name=$(basename "$dir")
        [ -e "/mnt/SDCARD/App/$name" ] || mv "$dir" /mnt/SDCARD/App/
    done
}

create_temp_dir() {
    mkdir -p /mnt/SDCARD/App.temp
    for dir in /mnt/SDCARD/App/*/; do
        # not over one of the same name left in App.temp (it would go inside)
        if [ -f "$dir/config.json" ] && [ ! -e "/mnt/SDCARD/App.temp/$(basename "$dir")" ]; then
            mv "$dir" /mnt/SDCARD/App.temp/
        fi
    done
}

read_and_store_labels() {
    temp_file="/mnt/SDCARD/temp_labels.txt"
    : > "$temp_file"

    for dir in /mnt/SDCARD/App.temp/*/; do
        if [ -f "$dir/config.json" ]; then
            label=$(awk -F'"' '/"label":/ {print $4}' "$dir/config.json")
            echo "$label:$dir" >> "$temp_file"
        fi
    done
}

sort_and_copy_back() {
    sort_order="$1"
    if [ "$sort_order" = "desc" ]; then
        sort_flag="-rf"
    else
        sort_flag="-f"
    fi

    # "label:folder", split at the LAST ":": a label can hold one ("RetroArch:
    # Expert"), a FAT folder name cannot. At the first one the folder read was
    # wrong, the app stayed in App.temp and was deleted with it.
    sort $sort_flag "$temp_file" | while read -r line; do
        dir="${line##*:}"
        mv "$dir" /mnt/SDCARD/App/
    done
}

cleanup() {
    #restart mainui to refresh app list (if called from a button/script while main is running)
    if pgrep "MainUI" > /dev/null; then
        pkill -2 "MainUI"
    fi

    # Never rm -rf: what could not move back is put back, or stays there.
    restore_left_over
    rmdir /mnt/SDCARD/App.temp 2> /dev/null
    rm -f "$temp_file"
}

main() {
    sort_order="${1:-asc}"
    restore_left_over
    create_temp_dir
    read_and_store_labels
    sort_and_copy_back "$sort_order"
    cleanup
}

main "$@"