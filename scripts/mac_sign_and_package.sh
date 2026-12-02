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

# 3) instalador: VST3 y AU a las carpetas de plugins del sistema
ROOT="$RUNNER_TEMP/pkgroot"; rm -rf "$ROOT"; mkdir -p "$ROOT/vst3" "$ROOT/au"
cp -R "$OUT"/*.vst3 "$ROOT/vst3/"; cp -R "$OUT"/*.component "$ROOT/au/"
pkgbuild --root "$ROOT/vst3" --install-location "/Library/Audio/Plug-Ins/VST3" --identifier com.donatello.audiorack.vst3 --version "$VERSION" "$RUNNER_TEMP/vst3.pkg"
pkgbuild --root "$ROOT/au" --install-location "/Library/Audio/Plug-Ins/Components" --identifier com.donatello.audiorack.au --version "$VERSION" "$RUNNER_TEMP/au.pkg"
cat > "$RUNNER_TEMP/dist.xml" <<XML
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
  <title>Donatello Audio Rack</title>
  <options customize="allow" require-scripts="false" hostArchitectures="arm64,x86_64"/>
  <choices-outline><line choice="vst3"/><line choice="au"/></choices-outline>
  <choice id="vst3" title="VST3"><pkg-ref id="com.donatello.audiorack.vst3"/></choice>
  <choice id="au" title="Audio Unit (AU)"><pkg-ref id="com.donatello.audiorack.au"/></choice>
  <pkg-ref id="com.donatello.audiorack.vst3">vst3.pkg</pkg-ref>
  <pkg-ref id="com.donatello.audiorack.au">au.pkg</pkg-ref>
</installer-gui-script>
XML
mkdir -p installer
productbuild --distribution "$RUNNER_TEMP/dist.xml" --package-path "$RUNNER_TEMP" --sign "$INST_ID" "installer/Donatello Audio Rack.pkg"

# 4) notarizar con Apple y grapar el ticket
xcrun notarytool submit "installer/Donatello Audio Rack.pkg" --apple-id "$APPLE_ID" --password "$APPLE_APP_PASSWORD" --team-id "$APPLE_TEAM_ID" --wait --timeout 30m
xcrun stapler staple "installer/Donatello Audio Rack.pkg"
spctl --assess --type install --verbose "installer/Donatello Audio Rack.pkg"
echo "Instalador firmado y notarizado: installer/Donatello Audio Rack.pkg"
