#!/bin/bash
# Firma, empaqueta (.pkg), notariza y grapa el plugin para Mac.
# Solo se ejecuta si existen los secretos de Apple en GitHub; si faltan, no hace nada (la compilación sigue igual).
set -euo pipefail
OUT="out"; VERSION="${1:-0.1.0}"
for v in MACOS_CERT_P12 MACOS_CERT_PASSWORD MACOS_INSTALLER_P12 MACOS_INSTALLER_PASSWORD APPLE_ID APPLE_APP_PASSWORD APPLE_TEAM_ID; do
  if [ -z "${!v:-}" ]; then echo "Falta el secreto $v: se omite la firma."; exit 0; fi
done

# 1) llavero temporal con los dos certificados
KC="$RUNNER_TEMP/firma.keychain-db"; KCP="$(uuidgen)"
security create-keychain -p "$KCP" "$KC"; security set-keychain-settings -lut 21600 "$KC"; security unlock-keychain -p "$KCP" "$KC"
echo "$MACOS_CERT_P12" | base64 --decode > "$RUNNER_TEMP/app.p12"
echo "$MACOS_INSTALLER_P12" | base64 --decode > "$RUNNER_TEMP/inst.p12"
security import "$RUNNER_TEMP/app.p12" -k "$KC" -P "$MACOS_CERT_PASSWORD" -T /usr/bin/codesign -T /usr/bin/productsign
security import "$RUNNER_TEMP/inst.p12" -k "$KC" -P "$MACOS_INSTALLER_PASSWORD" -T /usr/bin/productbuild -T /usr/bin/productsign
security set-key-partition-list -S apple-tool:,apple:,codesign: -s -k "$KCP" "$KC" >/dev/null
security list-keychains -d user -s "$KC" $(security list-keychains -d user | tr -d '"')
APP_ID=$(security find-identity -v -p codesigning "$KC" | grep "Developer ID Application" | head -1 | awk -F'"' '{print $2}')
INST_ID=$(security find-identity -v "$KC" | grep "Developer ID Installer" | head -1 | awk -F'"' '{print $2}')
echo "Firmando con: $APP_ID / $INST_ID"

# 2) firmar los plugins (runtime endurecido + sello de tiempo)
for b in "$OUT"/*.vst3 "$OUT"/*.component "$OUT"/*.app; do
  [ -e "$b" ] || continue
  codesign --force --deep --options runtime --timestamp --sign "$APP_ID" "$b"
  codesign --verify --strict --verbose=2 "$b"
done

# 3) un instalador por producto: cada uno lleva su VST3 y su AU
#    (el rack y AC Delay son dos productos distintos, no se mezclan en el mismo .pkg)
hacer_pkg () {
  local PROD="$1" IDBASE="$2"
  local VST="$OUT/$PROD.vst3" AU="$OUT/$PROD.component"
  if [ ! -e "$VST" ] && [ ! -e "$AU" ]; then echo "No esta $PROD en $OUT: se omite."; return 0; fi
  local ROOT="$RUNNER_TEMP/pkgroot-$IDBASE"; rm -rf "$ROOT"; mkdir -p "$ROOT/vst3" "$ROOT/au"
  local LINEAS="" CHOICES="" REFS=""
  if [ -e "$VST" ]; then
    cp -R "$VST" "$ROOT/vst3/"
    pkgbuild --root "$ROOT/vst3" --install-location "/Library/Audio/Plug-Ins/VST3" --identifier "$IDBASE.vst3" --version "$VERSION" "$RUNNER_TEMP/$IDBASE-vst3.pkg"
    LINEAS="$LINEAS<line choice=\"vst3\"/>"
    CHOICES="$CHOICES<choice id=\"vst3\" title=\"VST3\"><pkg-ref id=\"$IDBASE.vst3\"/></choice>"
    REFS="$REFS<pkg-ref id=\"$IDBASE.vst3\">$IDBASE-vst3.pkg</pkg-ref>"
  fi
  if [ -e "$AU" ]; then
    cp -R "$AU" "$ROOT/au/"
    pkgbuild --root "$ROOT/au" --install-location "/Library/Audio/Plug-Ins/Components" --identifier "$IDBASE.au" --version "$VERSION" "$RUNNER_TEMP/$IDBASE-au.pkg"
    LINEAS="$LINEAS<line choice=\"au\"/>"
    CHOICES="$CHOICES<choice id=\"au\" title=\"Audio Unit (AU)\"><pkg-ref id=\"$IDBASE.au\"/></choice>"
    REFS="$REFS<pkg-ref id=\"$IDBASE.au\">$IDBASE-au.pkg</pkg-ref>"
  fi
  cat > "$RUNNER_TEMP/dist-$IDBASE.xml" <<XML
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
  <title>$PROD</title>
  <options customize="allow" require-scripts="false" hostArchitectures="arm64,x86_64"/>
  <choices-outline>$LINEAS</choices-outline>
  $CHOICES
  $REFS
</installer-gui-script>
XML
  mkdir -p installer
  local PKG="installer/$PROD $VERSION.pkg"
  productbuild --distribution "$RUNNER_TEMP/dist-$IDBASE.xml" --package-path "$RUNNER_TEMP" --sign "$INST_ID" "$PKG"
  # 4) notarizar con Apple y grapar el ticket
  xcrun notarytool submit "$PKG" --apple-id "$APPLE_ID" --password "$APPLE_APP_PASSWORD" --team-id "$APPLE_TEAM_ID" --wait --timeout 30m
  xcrun stapler staple "$PKG"
  spctl --assess --type install --verbose "$PKG"
  echo "Instalador firmado y notarizado: $PKG"
}

hacer_pkg "Donatello Audio Rack" "com.donatello.audiorack"
hacer_pkg "AC Delay"             "com.donatello.acdelay"
