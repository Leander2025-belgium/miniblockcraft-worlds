#!/usr/bin/env bash
# Creates a dated, self-contained backup of the repository (all branches + LFS objects)
# under $BACKUP_DIR (default: ../metropolis-backups). Schedule it with cron/launchd/Task
# Scheduler, e.g. daily:  0 3 * * *  /path/to/metropolis/Tools/backup.sh
set -euo pipefail
REPO="$(git -C "$(dirname "$0")" rev-parse --show-toplevel)"
DEST="${BACKUP_DIR:-$REPO/../metropolis-backups}"
STAMP="$(date +%Y%m%d-%H%M%S)"
mkdir -p "$DEST"
git -C "$REPO" bundle create "$DEST/metropolis-$STAMP.bundle" --all
if git -C "$REPO" lfs env >/dev/null 2>&1 && [ -d "$REPO/.git/lfs/objects" ]; then
  tar -C "$REPO/.git/lfs" -cf "$DEST/metropolis-lfs-$STAMP.tar" objects
fi
# Keep the 14 most recent backups of each kind.
ls -1t "$DEST"/metropolis-*.bundle 2>/dev/null | tail -n +15 | xargs -r rm --
ls -1t "$DEST"/metropolis-lfs-*.tar 2>/dev/null | tail -n +15 | xargs -r rm --
echo "Backup written to $DEST ($STAMP)"
