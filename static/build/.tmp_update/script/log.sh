program=$logfile
log() {
    if [ -f $sysdir/config/.logging ]; then
        # One program for a line (date) instead of three; none for a script
        # that sets log_time while it writes many lines in a row.
        _log_head="($program) ${log_time:-$(date +"%Y-%m-%d %H:%M:%S")}:"
        echo -e "$_log_head" $*
        echo -e "$_log_head" $* >> "$sysdir/logs/$logfile.log"
    fi
}