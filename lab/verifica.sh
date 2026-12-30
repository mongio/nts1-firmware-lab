#!/usr/bin/env bash
set -euo pipefail
bash compile-target.sh
python3 build_candidate.py ../main-120.vsb
python3 make_r5.py
python3 make_r5b.py
cmp NTS1-MkI-Presets-LAB3-Installer-r5b.html ../web/NTS1-MkI-Presets-LAB3-Installer-r5b.html
bash host.sh
python3 test_target.py
python3 test_upgrade.py
node usb_test_installer.js
node usb_test_mock_installer.js
node usb_more.js
node test_editor.js
node test_mock_editor.js
python3 test_boot_rollback.py --from-r4
python3 test_boot_rollback.py
