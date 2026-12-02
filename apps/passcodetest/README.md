# Passcode Test

Experimental passcode controls and resident screen locking for Nano 7 firmware 39A10023. Set a four-digit code here. With the updated resident installed, pressing Power to turn the screen off presents the native unlock keypad; waking the Nano requires the code before returning to the previous screen. Home shortcuts, swipe-back gestures, Cancel at zero digits, and custom-app launches are blocked while locked. Cancel with digits entered acts as Delete.

Power/wake locking has passed the user’s hardware test. The startup lock and revised appearance are awaiting their hardware check. It is a UI lock, not encrypted storage or protection against a computer with USB access. The resident also arms the lock once at startup when a code is saved, then queues the keypad after Home initialization. Pre-desktop app auto-boot is deferred while locked. Returning from USB restores the keypad if necessary. Automatic-idle locking is not implemented. The recovery button clears the experimental code after the device is unlocked.

The app queries the native system-passcode backend before showing actions. With no code, use **Set code** and enter the same four digits twice. With a code, use **Verify code**, **Change code**, or **Turn code off**. **Forgot code / Reset** clears the experimental system code. Music and videos are not part of these operations.

Entered digits are masked. The diagnostic at `/Data/Passcode-Test.txt` records only the operation, result and whether a code is present. It does not record digits or keypad action addresses. Input buffers are cleared after operations and during app cleanup.

## Research

Earlier probes opened hidden native settings controllers. Calling them from the LVGL drawing callback crashed; view-bound timer messages provided the required UI-task context. Their partial layouts also required indicator views absent on initial entry. Borrowing complete volume-limit layouts allowed entry but produced overlapping panels and unreliable confirmation behavior.

The current build uses one LVGL interface and the verified native backend for system key 1. Volume-lock key 0 is untouched. Its backend table, status, setter, verifier and validator are checked before use. PIN arguments use native CString construction, assignment and destruction; the compact strings used for Silver action names have a different layout. Native operations run through the UI message queue, while widget changes run from the drawing callback.

The resident overrides only the unlock keypad layout (SUse 0x0dad0844), adding the standard native time/battery bar and a private dot/error template headed **Enter passcode**. The private canvas starts below the 27-pixel status bar and draws the native keypad panel image behind both the heading and the dots. Volume-limit templates and strings are unchanged. The native TCPasscodeUnlockVerifier checks system key 1. Its successful verification callback releases the resident gate and pops the keypad. Other pop requests cannot dismiss it while locked. The Power handler and global Home-action dispatcher run independently of the foreground Nano app; touch mailboxes and custom-app launch requests are also gated. Native credential state is not changed to simulate locking. The native drag-back recognizer’s permission slot (TSilverDragBackCntlr vtable 0x087ad85c +0x19c) returns false while locked, before interactive movement and pop-transition creation. It forwards to the original permission check after unlocking; keypad button taps use their normal path. Hardware testing showed the base-table check missed two native subclasses with inherited copies of the permission slot (tables 0x087a8f24 and 0x087be8c8). All three now use the lock gate. The resident also gates TSilverDragBackCoordinator’s start slot (0x087b9474 +0x94) before it marks a gesture active or moves the screen. LOCKSWIP breadcrumbs identify intercepted attempts without recording input.

A verified native power-handler replacement and a forwarding trampoline are rebuilt from stock bytes after warm reboot. Breadcrumbs LOCKINIT / LOCKPUSH / LOCKOPEN / LOCKFAIL contain no entered digits. A USB teardown may remove the keypad, but it does not clear the in-memory gate; the next Power or Home action attempts to restore it.

The resident no longer routes settings-passcode layout overrides. The previous probe is preserved in `research/native_probe_v15.c`; old tracing/layout modules are not linked by the current Makefile.

## Local checks

```sh
cc -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined -Iapps/passcodetest apps/passcodetest/passcode_store.c tools/test_passcode_store.c -o /tmp/passcode-store-test
/tmp/passcode-store-test
```

These checks cover state transitions and guarded calls with mocked firmware operations. Native storage interoperability and persistence still need hardware testing.

The host lock check covers blocked dismissal, Delete behavior, rejected verification, successful return, input wiping and retaining the lock when its view is destroyed:

```sh
cc -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined -Isdk -Isystem/silver_resident tools/test_screen_lock.c -o /tmp/screen-lock-test
/tmp/screen-lock-test
```

Hardware check: open any app, press Power off/on, try Home and an incorrect code, then enter the correct code. Repeat from Home and a built-in app. Check that the prior screen returns only after successful entry. USB remains available for research/recovery.

## USB recovery from a Mac

Connect one Nano and double-click `Remove Nano Passcode.command` in the repository root, or run `python3 tools/reset_nano_passcode.py` in Terminal. The script removes only `iPod_Control/Device/_locked` and `_unlocked`, then restarts the Nano to clear the cached code and lock state. It never reads or prints the saved code. It does not remove apps or media. The launcher needs this repository and Python 3; it is not a standalone file to move elsewhere.

The unlock status bar, keypad, heading and dots now use matching native upward exit animations (ANIM 8, -432 pixels), so they move in the same direction and timing instead of using the volume UI’s mixed exit directions. Entry and incorrect-code animations keep their native mappings. This animation change still needs a live visual check.
