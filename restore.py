#!/usr/bin/python3
"""Install this build and register one RDP connection with the GNOME Dock."""
import argparse
import hashlib
import os
import shutil
import subprocess
import tempfile
from pathlib import Path
from gi.repository import Gio, GLib

ROOT = Path(__file__).resolve().parent
APP_ID = "org.remmina.Remmina.NativePanel125"
ENTRY = APP_ID + ".desktop"

def write_once(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    try:
        with path.open("xb") as stream:
            stream.write(data)
    except FileExistsError:
        pass

def quote_arg(path):
    value = str(path).replace("%", "%%")
    for char in ('\\', '"', '`', '$'):
        value = value.replace(char, '\\' + char)
    return '"' + value.replace('\\', '\\\\') + '"'

def offer_click_to_minimize():
    source = Gio.SettingsSchemaSource.get_default()
    schema = source.lookup("org.gnome.shell.extensions.dash-to-dock", True) if source else None
    key = "click-action"
    action = "focus-minimize-or-appspread"
    if not schema or not schema.has_key(key) or not schema.get_key(key).range_check(GLib.Variant("s", action)):
        print("当前 Dock 不支持此单击选项，已跳过。")
        return
    dock = Gio.Settings.new_full(schema, None, None)
    if dock.get_string(key) == action:
        print("Dock 已启用单击最小化和恢复。")
        return
    if not dock.is_writable(key):
        print("Dock 单击设置不可写，已跳过。")
        return
    while True:
        try:
            answer = input("为整个 Dock 启用单击最小化和恢复？此设置影响所有应用。[y/N] ").strip().casefold()
        except EOFError:
            return
        if answer in ("", "n", "no", "否"):
            return
        if answer in ("y", "yes", "是"):
            break
        print("请输入 y 或 n，直接回车可保留现有设置。")
    if dock.set_string(key, action):
        Gio.Settings.sync()
        print("已启用 Dock 单击最小化和恢复。")
    else:
        print("未能保存 Dock 单击设置。")

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--profile", type=Path, help="Use an existing .remmina file in place")
    args = parser.parse_args()
    os.umask(0o077)
    payload = ROOT / "payload"
    binary = payload / "bin/remmina"
    plugins = payload / "lib/remmina/plugins"
    for path in [binary, plugins / "remmina-plugin-rdp.so", plugins / "remmina-plugin-secret.so"]:
        if not path.exists():
            raise SystemExit("缺少程序或插件。请先运行 ./build.sh，或使用含预编译程序的个人恢复包。")
        check = subprocess.run(["ldd", str(path)], capture_output=True, text=True, env=dict(os.environ, LC_ALL="C"))
        if check.returncode or "not found" in check.stdout:
            raise SystemExit("系统运行库不匹配。请按 README 安装依赖，必要时从源码重新编译。\n" + check.stdout)
    data_dir = Path(GLib.get_user_data_dir())
    config_dir = Path(GLib.get_user_config_dir()) / "remmina-wayland-125/remmina"
    profile = (args.profile.expanduser().resolve() if args.profile else data_dir / "remmina/windows-wayland-125.remmina")
    if args.profile:
        keyfile = GLib.KeyFile()
        keyfile.load_from_file(str(profile), GLib.KeyFileFlags.NONE)
        if keyfile.get_string("remmina", "protocol") != "RDP":
            raise SystemExit("指定的连接配置不是 RDP。")
    elif not profile.exists():
        snapshot = ROOT / "personal/windows.remmina"
        if snapshot.is_file():
            write_once(profile, snapshot.read_bytes())
        else:
            server = input("Windows 地址（主机名或 IP，可含端口）：").strip()
            if not server:
                raise SystemExit("需要 Windows 地址。")
            username = input("Windows 用户名（可留空）：").strip()
            keyfile = GLib.KeyFile()
            for key, value in {"name":"Windows 125%", "protocol":"RDP", "server":server,
                               "username":username, "scale":"0", "resolution_mode":"2",
                               "viewmode":"1", "window_maximize":"1"}.items():
                keyfile.set_string("remmina", key, value)
            write_once(profile, keyfile.to_data()[0].encode())
    write_once(config_dir / "remmina.pref", (ROOT / "display.pref").read_bytes())
    # Install under a content-derived name. Re-running the installer reuses the same build.
    fingerprint = hashlib.sha256()
    for path in sorted(p for p in payload.rglob("*") if p.is_file()):
        fingerprint.update(str(path.relative_to(payload)).encode() + b"\0")
        fingerprint.update(hashlib.sha256(path.read_bytes()).digest())
    parent = Path.home() / ".local/opt/remmina-wayland-125"
    parent.mkdir(parents=True, exist_ok=True)
    prefix = parent / fingerprint.hexdigest()[:16]
    if not prefix.exists():
        with tempfile.TemporaryDirectory(dir=parent) as scratch:
            staged = Path(scratch) / "payload"
            shutil.copytree(payload, staged, symlinks=True)
            try:
                staged.rename(prefix)
            except OSError:
                if not prefix.is_dir():
                    raise
    desktop = data_dir / "applications" / ENTRY
    desktop.parent.mkdir(parents=True, exist_ok=True)
    content = f"""[Desktop Entry]
Type=Application
Name=Windows 桌面（125%）
Icon=computer
Exec={quote_arg(prefix / 'windows-125')} -c {quote_arg(profile)}
Terminal=false
StartupNotify=true
StartupWMClass={APP_ID}
Categories=Network;RemoteAccess;
"""
    with tempfile.NamedTemporaryFile(dir=desktop.parent, delete=False, mode="w") as temporary:
        temporary.write(content)
    Path(temporary.name).replace(desktop)
    settings = Gio.Settings.new("org.gnome.shell")
    favorites = settings.get_strv("favorite-apps")
    if ENTRY not in favorites:
        system_app = "org.remmina.Remmina.desktop"
        index = favorites.index(system_app) + 1 if system_app in favorites else len(favorites)
        favorites.insert(index, ENTRY)
        if not settings.set_strv("favorite-apps", favorites):
            raise SystemExit("应用已安装。Dock 收藏设置不可写，可从应用菜单固定。")
        Gio.Settings.sync()
    print("已恢复「Windows 桌面（125%）」。可从 Dock 打开连接。")
    offer_click_to_minimize()

if __name__ == "__main__":
    main()
