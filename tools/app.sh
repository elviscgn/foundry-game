#!/bin/sh
# Makes Foundry.app in your own Applications folder: a button that builds what changed and starts the game from this folder.
set -e
here=$(cd "$(dirname "$0")/.." && pwd); app="${1:-$HOME/Applications}/Foundry.app"
mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources"; cp "$here/assets/foundry.icns" "$app/Contents/Resources/"
cat > "$app/Contents/Info.plist" <<X
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleName</key><string>Foundry</string><key>CFBundleIdentifier</key><string>game.foundry.play</string><key>CFBundleExecutable</key><string>Foundry</string><key>CFBundleIconFile</key><string>foundry</string>
<key>CFBundlePackageType</key><string>APPL</string><key>CFBundleShortVersionString</key><string>1</string><key>NSHighResolutionCapable</key><true/><key>LSMinimumSystemVersion</key><string>14.0</string><key>LSArchitecturePriority</key><array><string>arm64</string></array>
<key>LSApplicationCategoryType</key><string>public.app-category.simulation-games</string><key>NSDocumentsFolderUsageDescription</key><string>Foundry and your saved countries live in this folder.</string>
</dict></plist>
X
cat > "$app/Contents/MacOS/Foundry" <<X
#!/bin/sh
cd "$here" 2>/dev/null || { osascript -e 'display alert "Foundry moved" message "Run make app again in the game folder."'; exit 1; }
mkdir -p build; exec > build/app.log 2>&1
make -s -j8 all || echo "could not build, starting the last version that worked"
exec ./build/foundry "\$@"
X
chmod +x "$app/Contents/MacOS/Foundry"; codesign --force -s - "$app" 2>/dev/null; touch "$app"; echo "$app"
