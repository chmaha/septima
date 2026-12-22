#!/bin/sh
set -eu

if [ $# -ne 3 ]; then
    echo "usage: sh installer/package.sh linux|windows|macos <release artefacts> <output folder>" >&2
    exit 1
fi
system=$1
built=$(cd "$2" && pwd)
mkdir -p "$3"
out=$(cd "$3" && pwd)
root=$(cd "$(dirname "$0")/.." && pwd)
version=$(sed -n 's/^project(Septima VERSION \([0-9.]*\).*/\1/p' "$root/CMakeLists.txt")
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

documents() {
    mkdir -p "$1/Licences"
    cp "$root/docs/Septima-Manual.pdf" "$1/Septima Manual.pdf"
    cp "$root/LICENSE" "$1/LICENSE.txt"
    cp "$root/THIRD_PARTY_NOTICES.md" "$1/Licences/Notices.txt"
    cp "$root/assets/fonts/OFL.txt" "$1/Licences/Outfit.txt"
    cp "$root/libs/JUCE/LICENSE.md" "$1/Licences/JUCE.txt"
    cp "$root/libs/clap-juce-extensions/LICENSE.md" "$1/Licences/clap-juce-extensions.txt"
    cp "$root/libs/clap-juce-extensions/clap-libs/clap/LICENSE" "$1/Licences/CLAP.txt"
    cp "$root/libs/JUCE/modules/juce_audio_processors_headless/format_types/VST3_SDK/LICENSE.txt" "$1/Licences/VST3.txt"
}

linux() {
    name="Septima-$version-linux-x86_64"
    folder="$work/$name"
    mkdir -p "$folder"
    cp -R "$built/VST3/Septima.vst3" "$built/CLAP/Septima.clap" "$folder/"
    strip --strip-unneeded "$folder/Septima.clap" "$folder/Septima.vst3/Contents/x86_64-linux/Septima.so"
    documents "$folder"
    cp "$root/installer/linux/install.sh" "$folder/"
    chmod 755 "$folder/install.sh"
    tar -C "$work" --owner=0 --group=0 -czf "$out/$name.tar.gz" "$name"
}

windows() {
    folder="$work/files"
    mkdir -p "$folder"
    cp -R "$built/VST3/Septima.vst3" "$built/CLAP/Septima.clap" "$folder/"
    documents "$folder"
    target="$out/Septima-$version-windows-x64.exe"
    script="$root/installer/windows/Septima.nsi"
    if command -v cygpath >/dev/null 2>&1; then
        folder=$(cygpath -w "$folder")
        target=$(cygpath -w "$target")
        script=$(cygpath -w "$script")
    fi
    MSYS_NO_PATHCONV=1 makensis -V2 "-DVERSION=$version" "-DFILES=$folder" "-DTARGET=$target" "$script"
}

component() {
    stage="$work/$1"
    mkdir -p "$stage" "$work/packages"
    cp -R "$built/$2" "$stage/"
    bundle="$stage/$(basename "$2")"
    lipo "$bundle/Contents/MacOS/Septima" -verify_arch arm64 x86_64
    codesign --force --sign - --timestamp=none "$bundle"
    pkgbuild --analyze --root "$stage" "$work/$1.plist"
    buddy=${PLISTBUDDY:-/usr/libexec/PlistBuddy}
    if "$buddy" -c "Print :0" "$work/$1.plist" >/dev/null 2>&1; then
        "$buddy" -c "Set :0:BundleIsRelocatable false" "$work/$1.plist" 2>/dev/null || "$buddy" -c "Add :0:BundleIsRelocatable bool false" "$work/$1.plist"
    fi
    pkgbuild --root "$stage" --component-plist "$work/$1.plist" --identifier "com.github.chmaha.septima.$1" --version "$version" \
        --install-location "/Library/Audio/Plug-Ins/$3" "$work/packages/$1.pkg"
}

macos() {
    component vst3 VST3/Septima.vst3 VST3
    component clap CLAP/Septima.clap CLAP
    component au AU/Septima.component Components
    documents "$work/documents"
    pkgbuild --root "$work/documents" --identifier com.github.chmaha.septima.documents --version "$version" \
        --install-location "/Library/Application Support/Septima" "$work/packages/documents.pkg"
    mkdir "$work/resources"
    cp "$root/LICENSE" "$work/resources/LICENSE.txt"
    sed "s/@VERSION@/$version/g" "$root/installer/macos/distribution.xml" > "$work/distribution.xml"
    productbuild --distribution "$work/distribution.xml" --package-path "$work/packages" --resources "$work/resources" "$out/Septima-$version-macos.pkg"
}

case "$system" in
    linux|windows|macos) "$system" ;;
    *) echo "unknown system: $system" >&2; exit 1 ;;
esac
ls -l "$out"
