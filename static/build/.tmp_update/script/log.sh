program=$logfile
log() {
    if [ -f $sysdir/config/.logging ]; then
        # One program for a line (date) instead of three; none for a script
        # that sets log_time while it writes many lines in a row.
        # Nor for a line in the same second of uptime as the one before.
        _log_now=$log_time
        if [ -z "$_log_now" ]; then
            _log_up=""
            [ -r /proc/uptime ] && read -r _log_up _log_idle < /proc/uptime
            _log_up=${_log_up%.*}
            if [ -z "$_log_up" ] || [ "$_log_up" != "$_log_at" ]; then
                _log_at=$_log_up
                _log_date=$(date +"%Y-%m-%d %H:%M:%S")
            fi
            _log_now=$_log_date
        fi
        _log_head="($program) $_log_now:"
        echo -e "$_log_head" $*
        echo -e "$_log_head" $* >> "$sysdir/logs/$logfile.log"
    fi
}