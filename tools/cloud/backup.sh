#!/bin/bash
# Daily copy of the cloud data (servers, messages, keys) on the VPS itself, kept 14 days.
# Installed as /etc/cron.daily/orbit-backup by docs/CLOUD.md. Files are readable by root only.
set -e
DEST=/var/backups/orbit
install -d -m 700 "$DEST"
STAMP=$(date +%Y-%m-%d)
tar -czf "$DEST/orbit-$STAMP.tar.gz" --exclude='cmd' --exclude='host.log' -C /var/lib orbit-cloud orbit-dird orbit-relay orbit-servers
chmod 600 "$DEST/orbit-$STAMP.tar.gz"
find "$DEST" -name 'orbit-*.tar.gz' -mtime +14 -delete
