#!/bin/bash
set -euo pipefail
app_source=$1
app_name=$2
nlp_source=$3
nlp_name=$4
generated_directory=$5
root="dist/Open NoLimits 2"
rm -rf dist
mkdir -p "$root/app" "$root/tools" "$root/data"
cp -R "$app_source" "$root/app/$app_name"
cp "$nlp_source" "$root/tools/$nlp_name"
python3 .github/scripts/make_data_package.py assets/data "$generated_directory" "$root/data"
cp -R assets/help "$root/help"
case "$app_name" in
    *.exe) cp assets/setup.bat "$root/setup.bat" ;;
    *)
        cp assets/setup.sh "$root/setup.sh"
        chmod +x "$root/setup.sh" "$root/tools/$nlp_name"
        if [ -d "$root/app/$app_name" ]; then
            chmod +x "$root/app/$app_name"/Contents/MacOS/*
        else
            chmod +x "$root/app/$app_name"
        fi
        ;;
esac
find "$root" -name .DS_Store -delete
