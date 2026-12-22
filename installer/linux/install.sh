#!/bin/sh
set -eu

usage() {
    echo "usage: ./install.sh [--system] [--uninstall]"
    echo "  --system     for every user; run it with sudo"
    echo "  --uninstall  remove Septima; your saved presets stay"
}

system=no
remove=no
for option in "$@"; do
    case "$option" in
        --system) system=yes ;;
        --uninstall) remove=yes ;;
        --help|-h) usage; exit 0 ;;
        *) usage >&2; exit 1 ;;
    esac
done

if [ "$system" = yes ]; then
    if [ "$(id -u)" -ne 0 ]; then
        echo "Run this with sudo to install for every user." >&2
        exit 1
    fi
    vst3=/usr/lib/vst3
    clap=/usr/lib/clap
    documents=/usr/share/Septima
else
    vst3="$HOME/.vst3"
    clap="$HOME/.clap"
    documents="${XDG_DATA_HOME:-$HOME/.local/share}/Septima"
fi

if [ "$remove" = yes ]; then
    rm -rf "$vst3/Septima.vst3" "$clap/Septima.clap" "$documents/Septima Manual.pdf" "$documents/LICENSE.txt" "$documents/Licences"
    rmdir "$documents" 2>/dev/null || true
    echo "Septima is removed."
    exit 0
fi

cd "$(dirname "$0")"
if [ "$(uname -m)" != x86_64 ] || ! grep -qw avx2 /proc/cpuinfo; then
    echo "Septima needs an x86-64 processor with AVX2." >&2
    exit 1
fi
mkdir -p "$vst3" "$clap" "$documents"
rm -rf "$vst3/Septima.vst3" "$clap/Septima.clap"
cp -R Septima.vst3 "$vst3/"
cp Septima.clap "$clap/"
cp -R "Septima Manual.pdf" LICENSE.txt Licences "$documents/"
echo "Septima is installed in $vst3 and $clap."
echo "The manual is in $documents."
