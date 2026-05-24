#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

export NODE_ENV="${NODE_ENV:-production}"

VERSION="$(node -e "const p=require('./package.json'); process.stdout.write(p.version || '0.0.0')")"
OUT_DIR="$ROOT/dist-ios"
PAYLOAD_DIR="$OUT_DIR/Payload"
IPA_NAME="WhizKidAgent-ios-${VERSION}-unsigned.ipa"

echo "==> Prebuild iOS native project"
npx expo prebuild --platform ios --clean --non-interactive

cd "$ROOT/ios"
WORKSPACE="$(find . -maxdepth 1 -name '*.xcworkspace' -print -quit | sed 's#^\./##')"
if [[ -z "$WORKSPACE" ]]; then
  echo "No .xcworkspace found under ios/" >&2
  exit 1
fi

echo "==> Install CocoaPods"
pod install

SCHEME="$(xcodebuild -list -json -workspace "$WORKSPACE" | node -e "let s='';process.stdin.on('data',d=>s+=d);process.stdin.on('end',()=>{const j=JSON.parse(s); const schemes=(j.workspace&&j.workspace.schemes)||[]; process.stdout.write(schemes.find(x=>/WhizKid|Agent/i.test(x)) || schemes[0] || '');})")"
if [[ -z "$SCHEME" ]]; then
  echo "No Xcode scheme found in $WORKSPACE" >&2
  exit 1
fi

DERIVED_DATA="$ROOT/ios/DerivedDataUnsigned"
rm -rf "$DERIVED_DATA" "$PAYLOAD_DIR" "$OUT_DIR/$IPA_NAME"
mkdir -p "$PAYLOAD_DIR"

echo "==> Build unsigned iPhoneOS app: workspace=$WORKSPACE scheme=$SCHEME"
xcodebuild \
  -workspace "$WORKSPACE" \
  -scheme "$SCHEME" \
  -configuration Release \
  -sdk iphoneos \
  -destination 'generic/platform=iOS' \
  -derivedDataPath "$DERIVED_DATA" \
  CODE_SIGNING_ALLOWED=NO \
  CODE_SIGNING_REQUIRED=NO \
  CODE_SIGN_IDENTITY="" \
  DEVELOPMENT_TEAM="" \
  clean build

APP_PATH="$(find "$DERIVED_DATA/Build/Products/Release-iphoneos" -maxdepth 1 -name '*.app' -print -quit)"
if [[ -z "$APP_PATH" ]]; then
  echo "No built .app found under DerivedDataUnsigned" >&2
  exit 1
fi

echo "==> Package unsigned IPA"
cp -R "$APP_PATH" "$PAYLOAD_DIR/"
cd "$OUT_DIR"
/usr/bin/zip -qry "$IPA_NAME" Payload
rm -rf "$PAYLOAD_DIR"

echo "==> Created: $OUT_DIR/$IPA_NAME"
echo "This IPA is unsigned. Sign it with 全能签 / SideStore / AltStore / SignTools before installing on a real iPhone."
