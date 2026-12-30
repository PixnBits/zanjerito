# Diagnostics power buttons

Wrong if reboot or shutdown fires without confirm, is reachable over HTTP, or runs in tests, shots, or `--script`.

- Title becomes `DIAGNOSTICS`. Two cream buttons on the right of that sheet: Restart Pi (560,82 200×104) and Shut down Pi (560,198 200×104).
- Confirm sheets are partial (same 768×332 card). Cancel and Confirm. Cancel returns to Diagnostics. STOP stays at 404,360.
- Privilege: `/etc/sudoers.d/zan-kiosk-power` mode 0440, user `pi`, only `/usr/bin/systemctl reboot` and `poweroff`. The kiosk spawns `/usr/bin/sudo -n /usr/bin/systemctl reboot|poweroff` with `posix_spawn`. No shell. Installed by `install-kiosk.sh` (idempotent). Not polkit. Do not remove the stock Pi sudoers rule.
- Before spawn, if writes are on, probe `http://127.0.0.1:<port>/api/kiosk` for 400 ms and, on 2xx, POST `/api/run/cancel` for 400 ms. Port comes from `ZAN_API`, else 8080. Never use a non-loopback host. Failure does not block the spawn. Read-only skips the socket.
- Default exec refuses. `zk_sys_arm_real()` runs only from `main` when not `--script`, `--shot`, or `--shot-all`. Tests inject the runner and the STOP sender.
