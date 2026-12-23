#!/usr/bin/env bash
# Turns the backtraces of a Lattis log into function and file:line.
#
#   tools/symbolize.sh <log> [debug file]
#
# Reads "Lattis <version>" from the log's header, takes Lattis-<version>-x86_64.debug from the
# symbols folder tools/appimage.sh copies to ($XDG_DATA_HOME/lattis-symbols), and resolves each
# lattis(+0x...) frame of the "crashed:" and "main thread backtrace:" blocks. Other lines and
# frames (libc, Qt) are printed as they are. A second argument names the debug file to use
# instead; SYMBOLIZE_BINARY names the binary the frames belong to when it isn't "lattis"
# (the test helpers' crash logs, which carry no version).
set -euo pipefail

log="${1:-}"
if [ -z "$log" ] || [ ! -f "$log" ]; then
    echo "usage: tools/symbolize.sh <log> [debug file]" >&2
    exit 2
fi
binary="${SYMBOLIZE_BINARY:-lattis}"
debug="${2:-}"

if [ -z "$debug" ]; then
    version="$(sed -n '1s/^Lattis \([^ ]*\).*/\1/p' "$log")"
    if [ -z "$version" ]; then
        echo "symbolize: no 'Lattis <version>' on the first line of $log" >&2
        exit 1
    fi
    debug="${XDG_DATA_HOME:-$HOME/.local/share}/lattis-symbols/Lattis-$version-x86_64.debug"
fi
if [ ! -f "$debug" ]; then
    echo "symbolize: no debug file $debug (tools/appimage.sh keeps one per build)" >&2
    exit 1
fi
command -v eu-addr2line >/dev/null || { echo "symbolize: eu-addr2line (elfutils) not found" >&2; exit 1; }

in_block=0
while IFS= read -r line; do
    printf '%s\n' "$line"
    case "$line" in
        "crashed: "*|"main thread backtrace:"*) in_block=1; continue ;;
    esac
    # A block is the frame lines right after its heading.
    [[ "$line" == */*"(+0x"* || "$line" == *"["0x*"]" ]] || in_block=0
    [ "$in_block" = 1 ] || continue
    # lattis(+0x1234) is an offset into a position-independent binary; name() [0x4038d7] is what a fixed-address
    # one (the test helpers) prints, the address itself.
    if [[ "$line" =~ (^|/)"$binary"\(\+(0x[0-9a-f]+)\) ]] || [[ "$line" =~ (^|/)"$binary"\(\)" ["(0x[0-9a-f]+)\] ]]; then
        eu-addr2line -f -C -i -e "$debug" "${BASH_REMATCH[2]}" | sed 's/^/    /' || true
    fi
done < "$log"
