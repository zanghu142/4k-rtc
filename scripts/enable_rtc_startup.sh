#!/bin/bash
set -euo pipefail

# 用户和路径沿用 docs/rtc_startup_service.md，运行参数由 rtc_edge 的配置文件读取。
RTC_RUN_USER="${RTC_RUN_USER:-nvidia}"
SERVICE_NAME="rtc-startup.service"
TARGET_NAME="rtc_edge"

if [[ "${1:-}" == "--help" || "${1:-}" == "-h" ]]; then
  cat <<'HELP'
Usage: sudo bash scripts/enable_rtc_startup.sh

Creates startup.sh and rtc-startup.service, enables boot startup, and restarts it.
Overrides: RTC_RUN_USER, RTC_PROJECT_DIR, RTC_XMAKE_BIN
Defaults:  nvidia, /home/nvidia/workspace/rtc-framework,
           /home/nvidia/.local/bin/xmake
Room and runtime settings are read from rtc.cfg (edge section).
HELP
  exit 0
fi

fail() {
  printf 'Error: %s\n' "$*" >&2
  exit 1
}

[[ $# -eq 0 ]] || fail "Unknown argument; use --help"
[[ "$(uname -s)" == "Linux" ]] || fail "Run this script on the Linux edge device"
[[ "$(id -u)" == "0" ]] || fail "Run with sudo bash $0"
command -v systemctl >/dev/null || fail "systemctl not found"
[[ "$RTC_RUN_USER" =~ ^[a-zA-Z_][a-zA-Z0-9_.-]*\$?$ ]] || fail "Invalid RTC_RUN_USER"
account="$(getent passwd "$RTC_RUN_USER")" || fail "User not found: $RTC_RUN_USER"
IFS=: read -r _ _ _ _ _ run_home _ <<< "$account"
run_group="$(id -gn "$RTC_RUN_USER")"

RTC_PROJECT_DIR="${RTC_PROJECT_DIR:-$run_home/workspace/rtc-framework}"
RTC_XMAKE_BIN="${RTC_XMAKE_BIN:-$run_home/.local/bin/xmake}"
startup_path="$run_home/startup.sh"
service_path="/etc/systemd/system/$SERVICE_NAME"
service_search_path="/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin:$run_home/.local/bin"

# 这些值会写入 systemd 的标量和参数，拒绝说明符及会改变解析方式的字符。
for value in "$RTC_RUN_USER" "$run_home" "$RTC_PROJECT_DIR"; do
  [[ "$value" != *[$'\r\n\t%$"\\']* && "$value" != *' ' ]] ||
    fail "Unsupported character in service user or path: $value"
done
[[ "$run_home" == /* && "$RTC_PROJECT_DIR" == /* && "$RTC_XMAKE_BIN" == /* ]] ||
  fail "Home, project and xmake paths must be absolute"
[[ -d "$run_home" ]] || fail "Home directory not found: $run_home"
[[ -d "$RTC_PROJECT_DIR" ]] || fail "Project directory not found: $RTC_PROJECT_DIR"
[[ -x "$RTC_XMAKE_BIN" && -f "$RTC_XMAKE_BIN" ]] ||
  fail "xmake not executable: $RTC_XMAKE_BIN"
for path in "$startup_path" "$service_path"; do
  [[ ! -L "$path" ]] || fail "Refusing to overwrite a symlink: $path"
  [[ ! -e "$path" || -f "$path" ]] || fail "Not a regular file: $path"
done

temp_dir="$(mktemp -d)"
cleanup() {
  rm -f -- "$temp_dir/startup.sh" "$temp_dir/$SERVICE_NAME"
  rmdir -- "$temp_dir"
}
trap cleanup EXIT

# 使用 exec 保留退出码；systemd 停止服务时会同时停止其子进程。
{
  printf '#!/bin/bash\nset -euo pipefail\n\n'
  printf 'export PATH=%q\n' "$service_search_path"
  printf 'exec >> /tmp/rtc.log 2>&1\n'
  printf 'cd -- %q\n' "$RTC_PROJECT_DIR"
  printf 'echo "PATH=$PATH"\necho "whoami=$(whoami)"\n'
  printf 'exec %q r %q\n' "$RTC_XMAKE_BIN" "$TARGET_NAME"
} > "$temp_dir/startup.sh"

cat > "$temp_dir/$SERVICE_NAME" <<SERVICE
[Unit]
Description=RTC Auto Start Service
After=network-online.target
Wants=network-online.target

[Service]
Type=simple
User=$RTC_RUN_USER
WorkingDirectory=$RTC_PROJECT_DIR
ExecStart=/bin/bash "$startup_path"
Environment="PATH=$service_search_path"
Restart=on-failure
RestartSec=5

[Install]
WantedBy=multi-user.target
SERVICE

bash -n "$temp_dir/startup.sh"
if command -v systemd-analyze >/dev/null; then
  systemd-analyze verify "$temp_dir/$SERVICE_NAME"
fi

# 更新前备份文档中约定的两个文件，不修改项目配置或编译产物。
for path in "$startup_path" "$service_path"; do
  if [[ -f "$path" ]]; then
    cp -p -- "$path" "$path.bak"
  fi
done
install -m 0755 -o "$RTC_RUN_USER" -g "$run_group" "$temp_dir/startup.sh" "$startup_path"
install -m 0644 "$temp_dir/$SERVICE_NAME" "$service_path"

systemctl daemon-reload
systemctl enable "$SERVICE_NAME"
systemctl restart "$SERVICE_NAME"
systemctl status "$SERVICE_NAME" --no-pager
printf '\nLogs: journalctl -u %s -f\n' "$SERVICE_NAME"
printf 'Application log: /tmp/rtc.log\n'
