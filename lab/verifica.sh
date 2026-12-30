#!/usr/bin/env bash
set -euo pipefail
bash host.sh
bash compile-target.sh
python3 build_candidate.py ../main-120.vsb
python3 make_r6.py
cmp NTS1-MkI-LAB-Editor-r6.html ../web/NTS1-MkI-LAB-Editor-r6.html
python3 test_target.py
python3 test_upgrade.py
node usb_test_installer.js
node usb_test_mock_installer.js
node usb_more.js
node test_app_r6.js
node test_korg_answers.js
python3 test_boot_rollback.py --from-r4
python3 test_boot_rollback.py
