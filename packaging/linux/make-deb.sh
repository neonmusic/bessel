#!/bin/bash
# Il pacchetto .deb di BESSEL: il plugin VST3 e LV2 (per Sol DAW e le altre DAW), messo in /usr/lib/vst3 e /usr/lib/lv2.
#   Prima si compila (cmake --build build), poi:  packaging/linux/make-deb.sh  →  build/packages/bessel_<versione>_amd64.deb
# Si installa con doppio clic, o con: sudo apt install ./bessel_<versione>_amd64.deb
# Dentro non c'è niente di personale: i 100 suoni di fabbrica sono nel plugin; i banchi .syx scaricati (~/.config/BESSEL)
# restano fuori. Va bene per il sito.
set -euo pipefail
umask 022 # file 644 e cartelle 755 nel pacchetto

ROOT=$(cd "$(dirname "$0")/../.." && pwd)
BUILD="$ROOT/${BESSEL_BUILD:-build}"
OUT="$BUILD/packages"
ARTEFACTS="$BUILD/Bessel_artefacts/Release"
VST3="$ARTEFACTS/VST3/BESSEL.vst3"
LV2="$ARTEFACTS/LV2/BESSEL.lv2"
VERSION=$(sed -n 's/^project(BESSEL VERSION \([0-9.]*\)).*/\1/p' "$ROOT/CMakeLists.txt")
MAINTAINER=${BESSEL_MAINTAINER:-"Neon <neon.music.distribution@gmail.com>"}

# Un plugin compilato a metà è vuoto: meglio fermarsi
for so in "$VST3/Contents/x86_64-linux/BESSEL.so" "$LV2/libBESSEL.so"; do
    if [ ! -s "$so" ] || [ "$(stat -c %s "$so")" -lt 3000000 ]; then
        echo "Manca BESSEL compilato (o è vuoto): prima cmake --build $(basename "$BUILD")" >&2
        exit 1
    fi
done

mkdir -p "$OUT"
stage="$OUT/stage"
rm -rf "$stage"
mkdir -p "$stage/DEBIAN" "$stage/usr/lib/vst3" "$stage/usr/lib/lv2"
install -D -m 644 "$ROOT/LICENSE" "$stage/usr/share/doc/bessel/copyright"

cp -rL "$VST3" "$stage/usr/lib/vst3/"
cp -rL "$LV2" "$stage/usr/lib/lv2/"
find "$stage/usr/lib" -name "*.so" -exec strip --strip-unneeded {} +
find "$stage/usr/lib" -type d -exec chmod 755 {} +
find "$stage/usr/lib" -type f -exec chmod 644 {} +

# Le librerie che servono, chieste al sistema (dpkg-shlibdeps)
work="$OUT/shlibs"
rm -rf "$work"
mkdir -p "$work/debian"
printf 'Source: bessel\n\nPackage: bessel\nArchitecture: amd64\n' > "$work/debian/control"
depends=$(cd "$work" && dpkg-shlibdeps -O "$stage/usr/lib/vst3/BESSEL.vst3/Contents/x86_64-linux/BESSEL.so" "$stage/usr/lib/lv2/BESSEL.lv2/libBESSEL.so" 2>/dev/null \
          | sed -n 's/^shlibs:Depends=//p')
rm -rf "$work"

cat > "$stage/DEBIAN/control" <<CONTROL
Package: bessel
Version: $VERSION
Architecture: amd64
Maintainer: $MAINTAINER
Installed-Size: $(du -sk "$stage" | cut -f1)
Depends: $depends
Suggests: sol-daw
Section: sound
Priority: optional
Homepage: https://github.com/neonmusic/bessel
Description: BESSEL, an eight-operator FM synthesizer
 Eight operators, the 32 classic algorithms plus 16 new ones and a free
 routing matrix. A SIMPLE view with macros and MORPH, a CLASSIC view with
 every operator, .syx bank import and export, GENERATE and MUTATE, an FX
 page, GRAVITY (operators orbiting like planets) and LAB (microtuning,
 partial stretching, a step sequencer). 100 factory sounds.
 VST3 and LV2 plugin for Sol DAW and other DAWs.
 Free software (GNU AGPL v3), made by Neon.
CONTROL

dpkg-deb --root-owner-group -Zxz --build "$stage" "$OUT/bessel_${VERSION}_amd64.deb"
rm -rf "$stage"
ls -la "$OUT/bessel_${VERSION}_amd64.deb"
