# NanoApps Password Lock

A four-digit screen lock for iPod nano 7th generation running NanoApps on RetailOS firmware **39A10023**. The Passcode Test app manages the code; an updated NanoApps resident enforces it across the normal system interface.

With a code set, the Nano requests it after reboot and after pressing Power to turn the screen off. Home shortcuts, swipe-back and custom-app launches are blocked until verification succeeds. The unlock screen uses the native keypad with a time/battery bar and an **Enter passcode** heading.

## Quick install

You need a Nano already running a compatible NanoApps firmware/bootstrap. This repository does not include an IPSW or install that firmware merely by copying the app. The implementation is specific to **39A10023**; it has not been validated on other firmware builds.

1. Connect the Nano by USB and open its disk in Finder.
2. Save a copy of its existing `Library/resident.hbapp` somewhere on your Mac. This is your rollback copy.
3. Copy **[release/Library/resident.hbapp](release/Library/resident.hbapp)** into the Nano’s `Library` folder, replacing the existing resident.
4. Copy **[release/Apps/Passcode Test.nanoapp](release/Apps/Passcode%20Test.nanoapp)** into the Nano’s `Apps` folder. Copy the whole `.nanoapp` folder, including its three files. Alternatively unzip [release/passcodetest.zip](release/passcodetest.zip) and copy the resulting folder there.
5. Eject the Nano, then restart it. Resident changes require a restart.
6. Open **Passcode Test**, choose **Set code**, and enter the same four digits twice.
7. Press Power off/on to test the lock. Reboot once to test startup locking.

The supplied resident and app are a matched package. Copying only the app provides code-management controls but does not add the system-wide lock. The package contains no saved passcode, device address, captured firmware dump or personal device logs. Package versions and SHA-256 checksums are in [release/build.json](release/build.json) and [release/SHA256SUMS](release/SHA256SUMS).

Existing apps and media remain on the Nano. The resident is shared by every NanoApp; use the matching build here rather than deleting that runtime file.

## Using the lock

- **Set code:** enter a new four-digit code twice.
- **Verify code:** check the current code without changing it.
- **Change code:** verify the current code, then enter the new code twice.
- **Turn code off:** verify the current code and clear it.
- **Forgot code / Reset:** clear the experimental code from the management app after you have access to it. If you cannot unlock, use USB recovery below.

On the unlock keypad, enter four digits. Delete removes entered digits; it cannot dismiss an empty keypad. Entering an incorrect code leaves the Nano locked. Entering the correct code returns to the previous screen. The current exit animation gives the status bar, heading/dots and keypad matching upward movement; the latest animation adjustment still needs visual confirmation on hardware.

Startup locking is armed once per boot when a code is present. Returning to Home after a successful unlock does not immediately re-lock. USB-return handling restores the keypad if the native system removed its view during a disk-mode transition. Pressing Power locks again. Automatic locking from the inactivity timeout is not implemented.

## Forgot the code: Mac Terminal recovery

Connect **one Nano** by USB, then double-click **[Remove Nano Passcode.command](Remove%20Nano%20Passcode.command)** in the repository root. You can also run:

```sh
python3 tools/reset_nano_passcode.py
```

Keep the launcher together with this repository: it uses the included `tools` folder and `start` command. Python 3 is required. The USB helper builds automatically on first use; a source checkout therefore also needs Apple Command Line Tools (`xcode-select --install`). No separate Mac GUI app is required.

The script removes only these two native passcode files:

```text
iPod_Control/Device/_locked
iPod_Control/Device/_unlocked
```

It never reads or prints their contents, and it does not remove apps, music, videos or other preferences. It then restarts the Nano to clear the cached native credential and the resident’s in-memory lock state. If file removal succeeds but automatic restart fails, restart the Nano manually. Afterward you can set a new code in Passcode Test.

The script rejects unexpected symlinks or non-file entries before deleting either file. Its tests use temporary directories; running the tests does not reset a connected Nano.

## Disable or completely remove

**Disable locking:** use **Turn code off**, or run the USB recovery script. With no stored code, the resident leaves locking inactive.

**Remove the implementation:** clear the code first, replace `Library/resident.hbapp` with your saved compatible resident from before this installation, remove `Apps/Passcode Test.nanoapp`, eject and restart. Deleting only the app does not remove the lock, because the enforcement code lives in the resident. Do not simply delete the resident: it also provides the runtime for other NanoApps.

This is a UI access lock. It does not encrypt NAND storage, lock out a computer over USB, or protect against firmware modification. USB recovery is deliberately possible.

## What is included

| Path | Purpose |
| --- | --- |
| `release/Library/resident.hbapp` | Prebuilt resident with lock enforcement and unlock-screen resources. |
| `release/Apps/Passcode Test.nanoapp/` | Ready-to-copy management app. |
| `release/passcodetest.zip` | ZIP of that same app folder. |
| `apps/passcodetest/` | App source, native storage wrapper, UI-task queue and preserved earlier research modules. |
| `system/silver_resident/screen_lock.c` | Power/startup hooks, verification gate and navigation protections. |
| `system/silver_resident/screen_lock_layout.h` | Small native layout and transition descriptors; no bundled background bitmap. |
| `Remove Nano Passcode.command` | Mac Terminal launcher for USB recovery. |
| `tools/reset_nano_passcode.py` | Targeted passcode-file removal and restart. |
| `tools/test_screen_lock.c` | Host checks for gate, input cleanup and transition metadata. |

The rest of the repository is the NanoApps build/runtime foundation. The lock source is included so it can be rebuilt; it is not a binary-only patch.

## Build and local checks

For a fresh source checkout, use the NanoApps dependency setup:

```sh
./start deps
./start build passcodetest
make -s -C system/silver_resident
python3 tools/wrap_resident_slot.py \
  system/silver_resident/build/silver_resident.hbapp \
  build/firmware/Library/resident.hbapp
./start package passcodetest --output build/passcodetest.zip
```

The newly built resident is in `build/firmware/Library`, not automatically in `release`. Keep app and resident versions compatible when preparing a new package. The supplied app’s manifest requires resident version **1796190395** or later with this lock interface. Building just the app does not install a new resident; use the copy procedure above for both files.

Run host checks from the repository root:

```sh
cc -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined \
  -Isdk -Isystem/silver_resident tools/test_screen_lock.c -o /tmp/screen-lock-test
/tmp/screen-lock-test

cc -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined \
  -Iapps/passcodetest apps/passcodetest/passcode_store.c \
  tools/test_passcode_store.c -o /tmp/passcode-store-test
/tmp/passcode-store-test

cc -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined \
  -Iapps/passcodetest apps/passcodetest/passcode_ui_queue.c \
  tools/test_passcode_ui_queue.c -o /tmp/passcode-ui-test
/tmp/passcode-ui-test

python3 -m unittest discover -s tools -p test_reset_nano_passcode.py
```

Host checks cannot prove native screen rendering or every possible system-navigation path. Hardware checks should cover reboot, Power off/on, Home, swipe-back, wrong/correct codes, returning from USB, and reopening an app after unlocking.

## Research done

### Hidden native passcode support

The firmware already contains passcode models, keypads and several settings controllers, even though the normal settings interface does not expose a complete general-purpose screen lock. Early tests opened these hidden controllers directly. They revealed working native storage but also incomplete layouts, crashing submenu paths, overlapping panels and unreliable confirmation behavior.

The final management app uses a clean LVGL interface and the verified native backend. The unlock screen uses the dedicated native verifier instead of navigating through the broken settings flow.

### System code versus volume-limit code

The model returned by `0x08400d09` has a backend array at offset `0x38`. System key **1** selects the backend pointer at `model + 0x3c`; key 0 belongs to the volume-lock path and is left alone. The verified system backend has vtable `0x087f29c4`.

Its native setter, validator, verifier and code-present checks are reused. The wrapper checks the firmware and method table before calling them. These are reverse-engineered interfaces for this build, not stable public Apple APIs.

### Native string ABI and the misleading clear slot

Two native string representations appeared during the investigation. The passcode backend expects a two-word CString object, with its own constructor, assignment and destructor. The compact strings used for Silver action names have a different layout. Mixing them caused failed comparisons and unsafe behavior.

The backend’s vtable slot `+0x1c` initially looked like a reset operation. Disassembly showed it is a persistence dispatcher. The actual clear routine is `0x08498373`; it empties the credential, clears backend state and removes its two files. Storage operations validate four ASCII digits and check native status before invoking setters that can assert when called in the wrong state.

### UI-task ownership

LVGL events run inside the app’s drawing path. Calling native controller/navigation operations directly there caused crashes. A view-bound native timer message provided a verified way to defer those operations onto the UI task. Widget changes remain in the drawing callback. Timer cancellation and view destruction must detach callbacks before an app image can be unloaded.

The resident’s startup keypad is likewise queued after the current Home dispatch finishes, so it does not push a new screen while Home or USB-return handling is tearing down views.

### Missing keypad resources and misleading labels

The native unlock layout omitted the dot/error template required by the verifier. Borrowing complete volume-limit layouts helped expose the missing pieces, but also brought volume-specific labels and unrelated header controls into the screen.

The final lock layout combines the native status bar and keypad with private copies of the required heading/dot metadata. The heading has its own **Enter passcode** string, so normal volume-limit text is not globally replaced. Restoring an opaque black fill was insufficient to restore the intended appearance: the keypad’s native panel image also needed to sit behind the heading and dots. It is referenced from firmware rather than bundled as a new bitmap.

### Why enforcement belongs in the resident

The management app can close or be removed. Locking therefore lives in the heap-loaded NanoApps resident at `Library/resident.hbapp`, which runs outside the foreground app and is reloaded at boot. The Power handler is hooked at `0x0824037c`; startup checks whether a code exists and arms the same gate once per boot.

While locked, the resident blocks Home shortcuts and custom-app launches and stops lock-screen touches from reaching an underlying app’s touch mailbox. Successful native verification releases the gate and returns to the previous screen. Destroying the keypad view during USB transitions does not itself release the lock.

### Swipe-back bypass and the handlers that mattered

Blocking a controller’s ordinary pop/Cancel method did not stop interactive swipes. The screen could move offscreen and then be recreated, which was visibly wrong and could expose the underlying interface during the transition.

The initial drag-back permission hook also missed two native subclasses: each inherited a separate copy of the method pointer. The working build covers the permission slot `+0x19c` in all three tables: `0x087ad85c`, `0x087a8f24` and `0x087be8c8`.

A separate `TSilverDragBackCoordinator` manages interactive movement for individual screen transitions. Its start slot at `0x087b9474 + 0x94` is blocked before the gesture becomes active or moves the panel. Native keypad taps retain their usual path. The user confirmed the corrected swipe protection worked on hardware.

### Coordinated unlock animation

The borrowed status bar, keypad and dot templates originally used different exit maps, making pieces fly away in different directions. Their private transition maps now share the native upward exit animation: **ANIM 8**, with a vertical displacement of **-432 pixels**. Their exit timing matches; normal entry and incorrect-code transitions keep their original mappings. This coordinates the panels visually rather than implementing a new framebuffer animation engine. The latest upward-exit change has been built and installed but still needs visual confirmation.

### Warm reboots and memory lifetime

Firmware RAM can retain a previous boot’s patched entry points. The resident rebuilds forwarding trampolines from checked stock bytes and repoints the hooks to its current allocation; it does not call through stale pointers from an older resident image.

Resource descriptors and lock callbacks belong to the resident’s lifetime rather than the management app’s unloadable memory. The app executable is about **207 KiB**, with a roughly **49 KiB** icon stored separately. The current wrapped resident is about **29 KiB**. Referencing native UI assets keeps the executable comfortably below the practical image-size ceiling encountered during earlier NanoApp work.

### Recovery, diagnostics and limits

Native passcode files are under `iPod_Control/Device`. The `_locked` / `_unlocked` filenames describe native persistence state; they are separate from the resident’s current UI-lock flag. Removing them while the OS still has a credential cached does not immediately clear that running state, which is why USB recovery includes a restart.

Diagnostics record operation results and lock phases, never entered digits or keypad action addresses. The app writes `/Data/Passcode-Test.txt`; resident breadcrumbs include `LOCKINIT`, `LOCKBOOT`, `LOCKPUSH`, `LOCKOPEN`, `LOCKFAIL`, `LOCKDRAG` and `LOCKSWIP`. No credential readback is needed for diagnosis or reset.

On-device testing established working code entry, system-wide Power locking, startup presentation, the corrected background and swipe blocking. The latest coordinated upward animation remains a visual test item. Automatic-idle locking, cryptographic storage protection and firmware builds other than 39A10023 remain outside the implementation.

## Credits

Built on [NanoApps](https://github.com/nfzerox/NanoApps) and its existing resident, SDK and USB tooling. Upstream licenses and credits remain in [LICENSE](LICENSE), dependency directories and source headers. This repository’s additions are the passcode-management app, resident lock integration, native unlock resources, research notes and recovery scripts.
