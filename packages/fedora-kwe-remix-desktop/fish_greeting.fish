function fish_greeting --description 'Show fastfetch instead of the fish welcome message'
    if isatty stdout; and test -z "$FASTFETCH_RAN"; and command -q fastfetch
        set -gx FASTFETCH_RAN 1
        fastfetch
    end
end
