#!/usr/bin/env bash
# Configure the pinned, already replayed 26.8.3.1 Core for native Linux development.
set -euo pipefail
if [ "$#" -ne 1 ]; then
  echo "usage: $0 /absolute/path/to/patched/libreoffice-26.8.3.1" >&2
  exit 2
fi
source_dir=$(realpath "$1")
repo=$(realpath "$(dirname "$0")/../..")
if [ ! -f "$source_dir/configure" ] || [ ! -d "$source_dir/sw" ]; then
  echo 'Not a LibreOffice source tree' >&2
  exit 2
fi
if ! python3 -c 'import sys; assert sys.version_info >= (3, 12)' 2>/dev/null; then
  echo 'Python 3.12+ must be first on PATH for this native build and staging' >&2
  exit 2
fi
if [ ! -x /usr/bin/clang-18 ] || [ ! -x /usr/bin/clang++-18 ]; then
  echo 'Install the native Clang 18 toolchain first' >&2
  exit 2
fi
export CC=/usr/bin/clang-18 CXX=/usr/bin/clang++-18
export CCACHE_DIR="${CCACHE_DIR:-$repo/.local/core-26.8.3.1/ccache}"
export CCACHE_MAXSIZE="${CCACHE_MAXSIZE:-8G}"
# A source archive nested in the Modern checkout must not inherit Modern's Git BuildId.
export GIT_CEILING_DIRECTORIES="$repo${GIT_CEILING_DIRECTORIES:+:$GIT_CEILING_DIRECTORIES}"
cd "$source_dir"
./configure \
  --disable-gui --enable-headless --without-help --without-java --without-fonts \
  --with-galleries=no --with-theme=colibre --disable-skia --disable-dbus \
  --disable-gtk3 --disable-kf6 --disable-qt6 --disable-avmedia \
  --disable-mariadb-sdbc --disable-report-builder --disable-pdfium --disable-poppler \
  --disable-libcmis --disable-coinmp --disable-lpsolve --disable-sdremote --disable-ldap \
  --disable-odk --disable-zxing --disable-scripting --disable-cups --disable-dconf \
  --disable-gio --disable-extensions --disable-firebird-sdbc --disable-postgresql-sdbc \
  --disable-online-update --disable-werror --disable-optimized --without-doxygen \
  --with-parallelism=2 --with-system-libs --disable-eot --disable-xmlhelp --disable-gpgmepp \
  --without-system-cppunit --without-system-libwpg --without-system-libebook \
  --without-system-mythes --without-system-box2d --without-system-libfixmath \
  --without-system-boost --without-system-fast-float --without-system-frozen \
  --without-system-dragonbox --without-system-mdds --without-system-orcus \
  --without-system-zxcvbn --without-system-quickjs --without-system-afdko \
  --without-system-odbc --without-system-sane --without-system-epoxy --disable-pdfimport \
  --disable-compiler-plugins --without-system-md4c --without-system-xmlsec \
  --without-system-harfbuzz --without-system-graphite
