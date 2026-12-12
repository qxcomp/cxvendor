
if [ "$#" -eq 0 ]; then
    set -- "$(dirname "$(realpath "$0")")"
fi

# Resolve all directories to absolute paths before any pull. Each original
# arg is rotated to the end together with its absolute form, so "$@" ends
# up holding only absolute paths in the original order.
_count=$#
_i=0
while [ "$_i" -lt "$_count" ]; do
    _dir=$1
    shift
    if [ ! -d "$_dir" ]; then
        echo "upme.sh: not a directory: $_dir" >&2
        exit 1
    fi
    _absdir=$(realpath "$_dir") || exit 1
    set -- "$@" "$_absdir"
    _i=$((_i + 1))
done

for _absdir do
    (cd "$_absdir" && git pull --ff --rebase) || exit $?
done
