# Remmina Wayland 125%

每次从 Dock 启动时，客户端读取 Ubuntu 主屏的缩放比例，并向 Windows RDP 请求相同比例。主屏为 100%、125% 或 150% 时，Windows 会话也分别请求 100%、125% 或 150%。连接窗口最大化时隐藏标题栏，保留 GNOME Dock。Dock 中的「Windows 桌面（125%）」直接打开指定连接。

基于 [Remmina 1.4.43 源码](https://gitlab.com/Remmina/Remmina/-/commit/7be0cf2348d149c6bf5bd882fe91d3bec7d6aebb)，保留上游版权、许可证及本构建使用的补丁。完整源码位于 `source/`。在物理显示器上，原生呈现使用 Wayland 子表面、viewporter 和 fractional-scale 协议。在 Mac → Ubuntu → Windows 等嵌套连接中，若窗口位于 GNOME Mutter 的虚拟远程显示器上，则直接在 GTK 窗口中绘制，避免外层会话捕获时出现黑屏或局部停更。本版本针对单显示器 RDP；当前验证环境为 Ubuntu Desktop 26.04 x86_64、GNOME Wayland 和 FreeRDP 3。

## 从预编译安装包恢复

在新系统中登录 GNOME Wayland，在「设置 → 显示器」选择适合主屏的缩放比例。在解压后的目录运行：

```bash
./restore.py
```

可从 [GitHub Releases](https://github.com/westonfw/remmina-wayland-125/releases/latest) 下载预编译包，首次安装时填写 Windows 地址和用户名。个人恢复包已包含自己的连接参数。首次连接时输入 Windows 密码，并在出现证书确认时核对远端证书。若新系统缺少运行依赖，在 Ubuntu 26.04 可先运行：

```bash
sudo apt install remmina remmina-plugin-rdp remmina-plugin-secret python3-gi
```

安装末尾可选择为整个 Ubuntu Dock 启用单击最小化和恢复。输入 `y` 启用，直接回车或输入 `n` 保留现有设置。此选项影响所有应用。

## 从 GitHub 源码安装

在 Ubuntu 26.04 上安装构建依赖：

```bash
sudo apt install git build-essential cmake pkg-config libgtk-3-dev freerdp3-dev \
  libsecret-1-dev libjson-glib-dev libsodium-dev libssl-dev libcurl4-openssl-dev \
  libgcrypt20-dev libxkbfile-dev libwayland-dev libwayland-bin wayland-protocols \
  libpcre2-dev zlib1g-dev shared-mime-info intltool python3-gi
git clone https://github.com/westonfw/remmina-wayland-125.git
cd remmina-wayland-125
./build.sh
./restore.py
```

首次从公开源码安装时，恢复脚本会询问 Windows 地址和用户名。也可运行 `./restore.py --profile /完整路径/连接.remmina` 使用自己的 RDP 配置。其他 Ubuntu 或 FreeRDP 版本可能需要适配。

安装器把程序放入当前用户的 `~/.local/opt/remmina-wayland-125/`，注册桌面入口并将其加入 Dock。连接参数保存在用户数据目录，专用的显示偏好保存在用户配置目录的 `remmina-wayland-125/` 下。重复安装会复用同一构建，并保留已保存的连接、显示偏好和其他 Dock 收藏。
