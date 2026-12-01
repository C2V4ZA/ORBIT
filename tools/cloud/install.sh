#!/bin/bash
# Installs the ORBIT cloud services on an Ubuntu server (docs/CLOUD.md). Run as a sudo user:
#   sudo bash install.sh PUBLIC_IP          (from the unpacked orbit-cloud-src.tar.gz)
# Services (all as the unprivileged user "orbit", sandboxed by systemd):
#   orbit-relay      TCP 31400  relay: consoles reach hosts without showing each other their address
#   orbit-cloud      -          always-on ORBIT host (servers, messages) behind the relay
#   orbit-dird       TCP 8470   Discover list (signed) + anonymous daily app count
#   orbit-servers    TCP 8471   1.5: 24/7 servers for every player (one small host each)
#   orbit-dashboard  127.0.0.1:8480 only, reached through an SSH tunnel
set -euo pipefail
IP=${1:?usage: install.sh PUBLIC_IP}
SRC=$(cd "$(dirname "$0")/../../.." && pwd)   # contains orbit-ps3/ and build-tools/
export DEBIAN_FRONTEND=noninteractive
apt-get install -y -q build-essential python3 zlib1g-dev >/dev/null

# mbedTLS 2.28 (the version ORBIT is written and tested against), built once
if [ ! -f "$SRC/build-tools/mbedtls-2.28.10/library/libmbedtls.a" ]; then
    tar -xzf "$SRC/build-tools/mbedtls.tar.gz" -C "$SRC/build-tools"
    make -C "$SRC/build-tools/mbedtls-2.28.10" -j2 lib >/dev/null
fi
make -C "$SRC/orbit-ps3" -j2 build/orbit-cloud build/orbit-dird >/dev/null
echo "BUILD-OK"

id orbit >/dev/null 2>&1 || useradd --system --home /var/lib/orbit-cloud --shell /usr/sbin/nologin orbit
install -d -m 755 /opt/orbit/bin /opt/orbit/relay
install -m 755 "$SRC/orbit-ps3/build/orbit-cloud" "$SRC/orbit-ps3/build/orbit-dird" /opt/orbit/bin/
install -m 644 "$SRC/orbit-ps3/relay/orbit_relay.py" /opt/orbit/relay/
install -m 755 "$SRC/orbit-ps3/tools/orbit_dashboard.py" "$SRC/orbit-ps3/tools/orbit_cloud_manager.py" /opt/orbit/bin/
install -d -m 755 /opt/orbit/lang
install -m 644 "$SRC"/orbit-ps3/lang/*.lang /opt/orbit/lang/
install -m 755 "$SRC/orbit-ps3/tools/cloud/orbit-ctl" /usr/local/bin/orbit-ctl
install -m 755 "$SRC/orbit-ps3/tools/cloud/orbit-servers-ctl" /usr/local/bin/orbit-servers-ctl
install -m 755 "$SRC/orbit-ps3/tools/cloud/backup.sh" /etc/cron.daily/orbit-backup
for d in orbit-cloud orbit-dird orbit-relay orbit-servers; do install -d -o orbit -g orbit -m 700 /var/lib/$d; done
install -d -o orbit -g orbit -m 700 /var/lib/orbit-cloud/cmd

# Discover key (created once) and the cloud host's directory.cfg
sudo -u orbit /opt/orbit/bin/orbit-dird --key /var/lib/orbit-dird/dird.key --print-pub > /tmp/orbit-dird.pub
PUB=$(cat /tmp/orbit-dird.pub); rm -f /tmp/orbit-dird.pub
printf 'url http://%s:8470\npub %s\n' "$IP" "$PUB" | sudo -u orbit tee /var/lib/orbit-cloud/directory.cfg >/dev/null

HARDEN='NoNewPrivileges=yes
ProtectSystem=strict
ProtectHome=yes
PrivateTmp=yes
PrivateDevices=yes
ProtectKernelTunables=yes
ProtectKernelModules=yes
ProtectControlGroups=yes
RestrictSUIDSGID=yes
RestrictNamespaces=yes
LockPersonality=yes
MemoryDenyWriteExecute=yes
RestrictAddressFamilies=AF_INET AF_INET6 AF_UNIX
CapabilityBoundingSet=
User=orbit
Group=orbit
Restart=always
RestartSec=3'
unit() { # name description workdir memory exec
    cat > /etc/systemd/system/$1.service <<EOF
[Unit]
Description=$2
After=network-online.target
Wants=network-online.target
[Service]
WorkingDirectory=$3
ReadWritePaths=$3
MemoryMax=$4
ExecStart=$5
$HARDEN
[Install]
WantedBy=multi-user.target
EOF
}
# --quiet: the relay logs only warnings (never who joined what); addresses are never logged anyway
unit orbit-relay "ORBIT relay" /var/lib/orbit-relay 300M \
    "/usr/bin/python3 /opt/orbit/relay/orbit_relay.py --port 31400 --state /var/lib/orbit-relay/owners.json --quiet --trust $IP"
unit orbit-dird "ORBIT Discover directory" /var/lib/orbit-dird 100M \
    "/opt/orbit/bin/orbit-dird --port 8470 --state dird.json --key dird.key --usage usage.json --trust $IP"
unit orbit-cloud "ORBIT Cloud host" /var/lib/orbit-cloud 600M \
    "/opt/orbit/bin/orbit-cloud /var/lib/orbit-cloud $IP:31400 \"ORBIT Cloud\""
# 1.5: every player's 24/7 server is one small orbit-cloud host (about 8 MB RAM, KBs on disk,
# pictures limited to 16 MB per server); at most 200, 3 new ones per address and day
unit orbit-servers "ORBIT 24/7 servers" /var/lib/orbit-servers 2200M \
    "/usr/bin/python3 /opt/orbit/bin/orbit_cloud_manager.py --bin /opt/orbit/bin/orbit-cloud --root /var/lib/orbit-servers --relay $IP:31400 --port 8471 --max-servers 200 --per-day 3 --picture-kb 16384 --lang-dir /opt/orbit/lang --directory-cfg /var/lib/orbit-cloud/directory.cfg"
unit orbit-dashboard "ORBIT operator dashboard (127.0.0.1)" /var/lib/orbit-dird 100M \
    "/usr/bin/python3 /opt/orbit/bin/orbit_dashboard.py --port 8480"
# the dashboard reads dird + drops status commands into the cloud spool
sed -i 's#^ReadWritePaths=.*#ReadWritePaths=/var/lib/orbit-cloud/cmd#' /etc/systemd/system/orbit-dashboard.service
sed -i 's#^After=network-online.target#After=network-online.target orbit-relay.service#' /etc/systemd/system/orbit-cloud.service
sed -i 's#^After=network-online.target#After=network-online.target orbit-relay.service#' /etc/systemd/system/orbit-servers.service

# logs: short retention, nothing personal is written anyway
mkdir -p /etc/systemd/journald.conf.d
printf '[Journal]\nMaxRetentionSec=7day\nSystemMaxUse=300M\n' > /etc/systemd/journald.conf.d/orbit.conf
systemctl restart systemd-journald

ufw allow 31400/tcp comment 'ORBIT relay' >/dev/null
ufw allow 8470/tcp comment 'ORBIT Discover' >/dev/null
ufw allow 8471/tcp comment 'ORBIT 24/7 servers' >/dev/null
systemctl daemon-reload
systemctl enable --now orbit-relay orbit-dird >/dev/null 2>&1
sleep 1
systemctl enable --now orbit-cloud orbit-servers orbit-dashboard >/dev/null 2>&1
systemctl restart orbit-relay orbit-dird orbit-cloud orbit-servers orbit-dashboard
sleep 4
systemctl is-active orbit-relay orbit-dird orbit-cloud orbit-servers orbit-dashboard
echo "DIRECTORY-PUB $PUB"
echo "INSTALL-OK"
