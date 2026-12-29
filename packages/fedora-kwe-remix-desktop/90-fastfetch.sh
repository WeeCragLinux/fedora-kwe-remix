# Show system information when an interactive terminal starts
if [[ $- == *i* && -t 0 && -t 1 && -z ${FASTFETCH_RAN:-} ]] && command -v fastfetch >/dev/null 2>&1; then
    export FASTFETCH_RAN=1
    fastfetch
fi
