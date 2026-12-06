#!/usr/bin/env bash
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")" && pwd)
build_dir="$root/build"
mkdir -p "$build_dir"
touch "$build_dir/.trackerignore"
cmake -S "$root/source" -B "$build_dir" \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
  "-DCMAKE_INSTALL_PREFIX=$root/payload" -DCMAKE_INSTALL_LIBDIR=lib -DREMMINA_PORTABLE_PANEL=ON \
  -DREMMINA_GIT_REVISION=7be0cf2+wayland125 \
  -DREMMINA_RUNTIME_DATADIR=/proc/self/cwd/share \
  -DREMMINA_RUNTIME_LOCALEDIR=/proc/self/cwd/share/locale \
  -DREMMINA_RUNTIME_PLUGINDIR=/proc/self/cwd/lib/remmina/plugins \
  -DREMMINA_RUNTIME_UIDIR=/proc/self/cwd/share/remmina/ui \
  -DREMMINA_RUNTIME_THEMEDIR=/proc/self/cwd/share/remmina/theme \
  -DREMMINA_RUNTIME_RESDIR=/proc/self/cwd/share/remmina/res \
  -DREMMINA_RUNTIME_EXTERNAL_TOOLS_DIR=/proc/self/cwd/share/remmina/external_tools \
  -DREMMINA_TERM_CS_DIR=/proc/self/cwd/share/remmina/theme \
  -DWITH_FREERDP3=ON \
  -DWITH_RDP_WAYLAND_PANEL=ON \
  -DHAVE_LIBAPPINDICATOR=OFF \
  -DWITH_PYTHONLIBS=OFF \
  -DWITH_VTE=OFF \
  -DWITH_LIBSSH=OFF \
  -DWITH_CUPS=OFF \
  -DWITH_LIBVNCSERVER=OFF \
  -DWITH_SPICE=OFF \
  -DWITH_GETTEXT=OFF \
  -DWITH_TRANSLATIONS=OFF \
  -DWITH_WWW=OFF \
  -DWITH_NEWS=OFF \
  -DWITH_STATS=OFF \
  -DWITH_TIP=OFF \
  -DWITH_MANPAGES=OFF \
  -DWITH_UPDATE_DESKTOP_DB=OFF \
  -DWITH_ICON_CACHE=OFF
cmake --build "$build_dir" --parallel "${JOBS:-4}"
cmake --install "$build_dir"
install -m 755 "$root/windows-125" "$root/payload/windows-125"
