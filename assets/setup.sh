#!/bin/bash
cd "$(dirname "$0")" || exit 1
case "$(uname -m)" in
    arm64|aarch64) architecture=arm64 ;;
    *) architecture=x64 ;;
esac
case "$(uname -s)" in
    Darwin)
        platform=macos
        bundle=.app
        default="$HOME/Library/Application Support/Steam/steamapps/common/NoLimits 2"
        xattr -dr com.apple.quarantine . 2> /dev/null
        ;;
    *)
        platform=linux_$architecture
        default="$HOME/.local/share/Steam/steamapps/common/NoLimits 2"
        ;;
esac
nlp=tools/nolimits-nlp_$platform
echo "Open NoLimits 2 setup"
echo
echo "Enter the path of your NoLimits 2 folder (the folder that contains \"data\"),"
echo "or drag the folder into this window. Press Enter to use:"
echo "  $default"
read -e -r -p "> " source
source=${source#"${source%%[![:space:]]*}"}
source=${source%"${source##*[![:space:]]}"}
source=${source#\'}
source=${source%\'}
source=${source#\"}
source=${source%\"}
source=${source//\\ / }
source=${source%/}
[ -n "$source" ] || source=$default
if [ ! -f "$source/data/data2000.nlpx" ]; then
    echo
    echo "Not found: $source/data/data2000.nlpx"
    exit 1
fi
required=2.6.9.0
found=$(sed -n 's/.*Version v\([0-9.]*\).*/\1/p' "$source/readme.txt" 2> /dev/null | head -n 1)
if [ "$found" != "$required" ]; then
    echo
    if [ -n "$found" ]; then
        echo "Found NoLimits 2 v$found, Open NoLimits 2 requires v$required. Please update NoLimits 2."
    else
        echo "Open NoLimits 2 requires NoLimits 2 v$required. Please update NoLimits 2."
    fi
    exit 1
fi
echo
echo "Copying game files from \"$source\" ..."
for folder in "altpac demos" cartextures controller_config openvr parks plugins "scene objects" telemetry; do
    [ -d "$source/$folder" ] && cp -R "$source/$folder" .
done
if [ -d "$source/help" ]; then
    mv help help.update
    cp -R "$source/help" help
    cp -R help.update/. help/
    rm -rf help.update
fi
for file in "EULA.txt" "readme.txt" "DO NOT ADD OR CHANGE ANY FILES.txt"; do
    [ -f "$source/$file" ] && cp "$source/$file" .
done
echo
echo "Converting game data, this takes a few minutes ..."
for package in "$source"/data/*.nlpx "$source"/data/*.nlpz; do
    [ -f "$package" ] || continue
    stem=$(basename "${package%.*}")
    "$nlp" convert "$package" "data/$stem.nlp" || { echo "Conversion failed: $package"; exit 1; }
done
echo
echo "Done. Start app/open_nolimits2_$platform${bundle:-}"
