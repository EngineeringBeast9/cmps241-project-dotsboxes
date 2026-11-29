# Alpine Linux VM: boot directly into Dots and Boxes

The goal is an Alpine console that immediately shows the game, without a GUI or a login prompt. These instructions use the BusyBox `init` console entry; no root password is embedded in any script.

## 1. Install Alpine

1. Create a VirtualBox VM and boot an Alpine **Virtual** ISO (x86_64). Assign a small virtual disk, at least 1 GB RAM, and one CPU.
2. Log in as `root` on the installer image and run `setup-alpine`. Install onto the VM disk, then reboot into the installed system.
3. Install build/debug tools:

   ```sh
   apk update
   apk add build-base make git gdb valgrind python3
   ```

4. Clone your GitHub repository or transfer the source folder into the VM. Run `make clean && make && make test` in its project directory.
5. Install the compiled executable:

   ```sh
   install -m 0755 dots /usr/local/bin/dots
   ```

## 2. Configure tty1 autostart

Alpine normally uses BusyBox `init` and an `/etc/inittab` entry for a login prompt on `tty1`.

1. Keep a recovery copy: `cp /etc/inittab /etc/inittab.before-dots`
2. Open `/etc/inittab` as root with `vi /etc/inittab`.
3. Comment out **only the existing `tty1::respawn:` login/getty entry**.
4. Add this entry:

   ```text
   tty1::respawn:/usr/local/bin/dots
   ```

5. Leave the other tty entries alone, so `tty2` can still be used for recovery.
6. Reboot and confirm the game appears directly on tty1 without a login prompt.

If the game quits, BusyBox `init` starts it again. The game therefore behaves as the VM's console application.

**Security:** Keep the VM isolated from untrusted networks. Retain password-protected console access on other virtual terminals. The game normally requires no root privileges, so a dedicated unprivileged user is preferable for a production deployment.

## 3. Verify on the actual VM

- Take a screenshot after reboot, before interacting. The initial board/menu should be visible with no credential prompt.
- Play multiple moves, complete a box, and demonstrate that the capturing player gets the next turn.
- Exit/restart the program and verify the autostart entry works consistently.
- Test `make clean && make && make test` and run Valgrind with the final source revision.
- Record the Alpine version (`cat /etc/alpine-release`), build command, GDB breakpoints, Valgrind output, and any bugs found in the report.

## 4. Recovery if the game fails on boot

Press `Alt+F2` in the VM console (some hypervisors require their host key), log in at `tty2`, and inspect `ls -l /usr/local/bin/dots`. Restore the original inittab if necessary:

```sh
cp /etc/inittab.before-dots /etc/inittab
reboot
```

If the VM only provides one usable console, boot the Alpine rescue/installer ISO to repair `/etc/inittab` instead.

## 5. Optional bonus networking

If the bonus mode is implemented, use two bridged or host-only-networked VMs with distinct IP addresses and validate a two-machine session. Document the port and the server/client launch sequence. For safety, allow connections only on a trusted lab network.
