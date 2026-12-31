#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
export PATH="/opt/homebrew/bin:/Applications/CMake.app/Contents/bin:$PATH"
[[ "$(uname -s)" == Darwin ]] || { echo "Se necesita macOS."; exit 1; }
host_arch="$(uname -m)"
case "$host_arch" in
  arm64) target_arch="arm64"; suffix="arm64";;
  x86_64) target_arch="x86_64;arm64"; suffix="universal";;
  *) echo "Arquitectura no soportada: $host_arch"; exit 1;;
esac
xcodebuild -version
cmake --version
mkdir -p build
if [[ ! -d JUCE ]]; then
  curl --fail --location --retry 3 https://codeload.github.com/juce-framework/JUCE/tar.gz/refs/tags/8.0.6 -o build/juce.tar.gz
  echo "95752f8e8b37d802b4c10182bc757de7d88f0c8899e879afa8798589be306a11  build/juce.tar.gz" | shasum -a 256 -c -
  tar xzf build/juce.tar.gz -C build
  mv build/JUCE-8.0.6 JUCE
fi
xcrun clang++ -std=c++17 -O2 Tests.cpp -o build/prueba
printf "Runner de pruebas: %s\n" "$host_arch" | tee build/results.txt
build/prueba | tee -a build/results.txt
cmake -S . -B build -G Xcode -DCMAKE_OSX_ARCHITECTURES="$target_arch" -DCMAKE_OSX_DEPLOYMENT_TARGET=12.0
cmake --build build --config Release --target Mutante_VST3 --parallel 2
cmake --build build --config Release --target CheckMutante --parallel 2
vst="$PWD/build/Mutante_artefacts/Release/VST3/MUTANTE.vst3"
host="$PWD/build/CheckMutante_artefacts/Release/CheckMutante"
binary="$vst/Contents/MacOS/MUTANTE"
[[ -x "$binary" && -x "$host" ]]
lipo "$binary" -verify_arch arm64
if [[ "$suffix" == universal ]]; then lipo "$binary" -verify_arch x86_64; fi
lipo "$binary" -archs | tee -a build/results.txt
codesign --force --sign - "$vst"
codesign --verify --strict "$vst"
"$host" "$vst" | tee -a build/results.txt
work="$(mktemp -d "$PWD/build/stage.XXXXXX")"
mkdir -p "$work/root" "$work/out"
ditto "$vst" "$work/root/MUTANTE.vst3"
base="MUTANTE-0.5.0-$suffix"
pkgbuild --root "$work/root" --install-location /Library/Audio/Plug-Ins/VST3 --identifier com.mutante.instrument.pkg --version 0.5.0 --ownership recommended "$work/out/$base.pkg"
pkgutil --payload-files "$work/out/$base.pkg" > "$work/files"
grep -F 'MUTANTE.vst3/Contents/MacOS/MUTANTE' "$work/files"
ditto -c -k --keepParent "$vst" "$work/out/$base-vst3.zip"
ditto -x -k "$work/out/$base-vst3.zip" "$work/unpacked"
codesign --verify --strict "$work/unpacked/MUTANTE.vst3"
cp INSTALAR.txt build/results.txt "$work/out/"
(cd "$work/out" && shasum -a 256 *.pkg *.zip > SHA256SUMS.txt)
mkdir -p dist
cp "$work/out/"* dist/
if [[ -z "${CI:-}" ]]; then open dist; fi
