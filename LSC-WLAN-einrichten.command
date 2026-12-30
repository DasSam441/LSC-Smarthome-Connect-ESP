#!/bin/zsh
set -eu
cd -- "${0:A:h}"
for interpreter in "$PWD/.venv/bin/python" "$HOME/esp/LSC-C5-Test/Einrichtung/.venv/bin/python" "$(command -v python3 || true)"; do
  if [[ -x "$interpreter" ]] && "$interpreter" -I -c 'from serial.tools import list_ports' 2>/dev/null; then
    exec "$interpreter" -I -B -u tools/wlan_einrichten.py "$@"
  fi
done
echo 'Python mit pyserial fehlt. Die Einrichtung ist in docs/KOPPLUNG.md beschrieben.'
exit 1
