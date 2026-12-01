# MFS_1 App Control — Bench Checklist

Hardware verification deferred during subagent execution of
`docs/superpowers/plans/2026-09-12-app-control.md` (2026-09-13). No agent flashed the
board or touched the J-Link. Work through this in order. Record the result against
each item, and fix before moving on if an item marked **STOP** fails.

**Setup.** Close JLinkRTTViewer before flashing, and reopen it afterwards.
`nrfutil device device-info --serial-number 853003346` must report an nRF54L.

```bash
cd /Users/andi/nordic/ncs/v3.2.4/class_mfs_1
tools/flash_device.sh MFS1-0926-00001 --unlocked   # bench unit: build, recover, provision the KMU, program
```

Since 2026-11-15 (§5l) every device is built, keyed and flashed only through
`tools/flash_device.sh`; `credentials.conf` no longer reaches a firmware build. Any item
here that reads RTT needs `--unlocked` (a locked device has no RTT); never deploy an
unlocked device. The bench unit needs `secrets/MFS1-0926-00001.conf` first (§5l item 13).

RTT: device `nRF54L05_M33`, SWD, 4000 kHz. App: `cd ../class_app && flutter run -d macos`
(the Mac clock must be network-synced).

## 1. Crypto self-test (Task 8) — STOP if it fails

- [x] Boot log shows `Crypto self-test passed: 3 command vectors and the time-sync vector match.`
- [x] Then `Device 0x........ ready. Clock INVALID until a provisioner time sync.`
- [x] If it fails, record the line. Suspect CRACEN and the 4-byte tag or the 11-byte nonce (`PSA_ERROR_NOT_SUPPORTED` = -134). Do not weaken the test.
- [x] Once it passes, mark spec §9 item 5 RESOLVED (with the log line) and delete the "PSA self-test on target" row from `docs/tan-scheme.md` §11.
- [x] Rebuild **without** `-DEXTRA_CONF_FILE` and flash. Expect `Credentials missing or malformed`, and the device boots Inactive. Reflash the credentials build.

## 2. Boot and access state (Task 9)

- [x] First boot: `No access state stored - first boot, no day floor.`
- [x] `Passive scan started: 100 ms window every 5970 ms.` (verified on hardware 2026-09-15 —
  this line was last observed on hardware at the earlier 5906 ms default)
- [x] Temporarily enable `CONFIG_THREAD_ANALYZER=y` (and `CONFIG_THREAD_ANALYZER_AUTO=y` or a manual call point), flash, provision, send a command and trigger the device, then record the reported high-water marks for the main thread and the Bluetooth RX thread. Revert the Kconfig afterwards.

## 3. Provisioning and commands, end to end (Task 13)

- [x] Device picker → clock icon → **Send time sync**. Within 30 s: `Clock set by provisioner: unix ..., day ..., HH:MM UTC`, and HH:MM matches the Mac's UTC time.
- [x] Send the time sync again: nothing is logged (the clock is valid).
- [x] MFS_1 screen, Armed off, move sliders, **Send**. The `Command slot 1 n 0:` line shows exactly the app's values, the current UTC minute, and **one blink** on LED A.
- [x] **Send** again without changes: `n 1` (new bytes each time).
- [x] Reset the board (`nrfutil device reset --serial-number 853003346`). Expect `Access state restored: day floor <today>` and the clock invalid. A **Send** logs nothing. Provision, **Send**: accepted, and `n` continues upward.
- [x] Leave the board powered past 04:00 UTC with no commands, reset it, and confirm the restored floor is the new day (the daily rollover persisted without commands).

## 4. Detection engine (Task 14)

- [x] Tune (Armed off) with activations 3 and cooldown 8 s (byte 66), **Send** (one blink). Handle the device: LED B lights about 5 s per detection.
- [x] Armed on, **Send**: **rapid flash**. Tap three times with pauses: `Activation 1 of 3`, `Cooldown started: 8 s`, `Cooldown elapsed - detection re-armed`, … `Output ASSERTED`.
- [x] Tapping during the cooldown does **not** increment the count.
- [x] Power-cycle: the boot `Settings:` line shows the values sent (NVS).

## 5. Delay and interlock (Task 15) — STOP if 5.3 fails

1. [ ] Disarm if not already; Settings page, activations 1, delay 30 s, **Send** (single blink); Arm page, Send Armed (rapid flash); trigger. Expect `TRIGGER PENDING: firing in 30 s` and `Scan cadence now CONTINUOUS`.
2. [ ] Wait the full 30 s: `Output ASSERTED`, LED B and the fire output for **about 5 s**, then `Output cleared`, `Trigger complete - latched Inactive.`, and LED A lights.
3. [ ] **Repeat, and at about 15 s, Arm page Send Disarmed**: **double blink**, `Disarmed with a trigger PENDING`, the output **never** asserts, and the scan returns to duty-cycled. **This is the most important check on the list.**
4. [ ] Repeat and **reset mid-delay**: comes up Inactive, clock invalid, no trigger.
5. [ ] Settings page, delay 0, **Send** (single blink); Arm page, Send Armed; firing is immediate.

## 6. Armed path, one-shot, LED A (Task 16) — STOP if 6.2–6.4 fail

1. [ ] Disarm if not already; Settings page, **Send**: one blink. Report+Trig and Report are disabled in the app's mode selector as of the final fix wave (Task 18 item 3) - confirm they cannot be selected and the note under the selector is visible. To exercise the firmware's refusal directly, send a hand-crafted slot-0 command with the mode bits set to `10` (Report): expect **one blink** (SettingsApplied, not ModeChanged - the mode is refused) and `Mode 2 refused - reporting is not implemented yet; device stays Trigger only.`. Power-cycle and confirm the boot `Settings:` line still reports mode 0.
2. [ ] Arm page, Send Armed (activations 1, delay 0 already stored): rapid flash. **While still armed**, go out of range (or cover the device) so the Disarm is not heard, Arm page, Send Disarmed, then press **Disarmed — open settings** anyway; come back in range (uncover the device), Settings page, **Send**: expect **rapid flash** (Armed replay), RTT `Armed: Settings from slot 1 n X changes nothing - replaying Armed.`, and the device still armed (tap: fires). Back on the Arm page, Send Armed again: **rapid flash replay**, `Armed: Arm from slot 1 n ... changes nothing - replaying Armed.`.
3. [ ] Trigger: output for about 5 s, then `Trigger complete - latched Inactive.`. Trigger again: **the output never asserts**.
4. [ ] Arm with delay 60 s, trigger, and within the minute, Arm page Send Disarmed: **double blink**, `Disarmed with a trigger PENDING`, no fire. Settings page, change activations to 7, **Send**: one blink, and `Applied:` now shows 7.
5. [ ] **Tune-then-arm (the fixed hazard):** Settings page, activations 1 and delay 60 s, **Send** (single blink); handle the device, then Arm page Send Armed within 60 s. The output must **not** assert a minute later.
6. [ ] Build with `CONFIG_MFS_DEBUG_LED=n` in prj.conf, flash, provision, and Arm page Send Armed: the rapid flash still plays, LED A is **dark** afterwards. Disarm (slow flash), then Settings page **Send** (one blink) and confirm LED A stays dark afterwards. Restore `CONFIG_MFS_DEBUG_LED=y`.
7. [ ] Arming failure (optional, needs the ADXL367 disconnected): after the 10 s exit delay, **three long pulses on LED B**, no LED A flash, device Inactive - see §5c item 7.

## 7. iPhone advertising interval (Task 13, spec §9 item 2) — DONE 2026-09-14

- [x] Measured with a second nRF54L15 DK running `tools/uuid_observer` (a
  continuous passive scanner logging every UUID with a timestamp) instead of the
  in-firmware `LOG_INF()` patch originally planned below: **~35 ms, steady for
  30 s, ~800 adverts per Send** (iOS 26.6.1, foreground, release build, slot 3).
  Materially different from the Mac's 187.5 ms.
- [x] Against the iPhone, MFS_1's `CONFIG_MFS_SCAN_DIAG` counters showed 2–3
  adverts caught in every 100 ms scan window and every command heard at the
  first scan — no `kAdvertiseWindow` or detection-table change is needed on the
  iPhone side. The Mac's 187.5 ms interval was the actual problem: it is close
  to an integer multiple of the old 6000 ms scan period (see the 2026-09-14
  bench log entry below), fixed by moving the default to 5906 ms
  (`docs/superpowers/specs/2026-09-14-scan-reliability-amendment.md`).
- [x] `CLAUDE.md`'s interval note updated with both measured values and the
  no-near-multiple rule.

Original recipe (superseded by the observer tool above; kept for reference):

- Temporarily raise `CONFIG_BT_RX_STACK_SIZE` to 4096 in `prj.conf` for this step - the added `LOG_INF()` below runs on the Bluetooth RX thread in immediate log mode, and the normal 2048-byte stack is sized on the assumption that this thread never logs (see the comment on `s_dropped` in `src/command_scanner.cpp`). Revert afterwards.
- Temporarily add `LOG_INF("UUID seen at %lld ms.", k_uptime_get());` at the top of `parseAdStructure()`'s UUID branch in `src/command_scanner.cpp`, flash, `flutter run -d <iphone>`, and **Send** once. Record the interval between timestamps. **Revert both changes and reflash.**

## 8. Recovery notes

- A corrupt `access/v1` record makes the firmware refuse commands on every boot (`Stored access state is invalid`). The only recovery is a wired erase of the settings partition, followed by re-provisioning.
- If the scanner is lost while arming or armed — mid exit delay, idle, or with a trigger delay pending — the device **fails safe** (owner rule 2026-09-14, superseding the 2026-09-13 "still fires" decision): the pins are isolated, the device goes Inactive with arming and any pending trigger cancelled and nothing fires, the warning plays on LED B (`WARNING (light TBC): scanner not running while arming or armed - a disarm could not be heard (-19)!`), and RTT logs `Scanner not running while arming or armed - disarmed (fail safe)!`. No LED A acknowledgement. `Trigger suppressed: the scanner was not running during the delay (fail safe)!` **can** appear on target: when the loss happens inside the detection engine's own tick (restoring duty-cycled scanning at the delay's expiry, start and fallback both failing) the engine suppresses the trigger first, and the scanner fail-safe follows on the next tick (~100 ms). The loss is latched (`CommandScanner::TakeScanLost()`), so that disarm and its warning follow even if `serviceScanHealth()` has already restarted the scanner. What must never appear is `Trigger suppressed…` **without** the `Scanner not running while arming or armed - disarmed (fail safe)!` line within a tick after it — that would mean the fail-safe disarm was missed.
- A scanner loss while the output is **asserted** cuts the fire pulse short: pins driven low and disconnected, Inactive, detection restarted disarmed. `Trigger complete - latched Inactive. Re-arming needs an engineer command.` does **not** follow, because the fail-safe, not the trigger latch, made the device Inactive (arming sequence amendment §4.2). Correct under the always-fail-safe rule.
- If the fail-safe's pin disable also fails, only the two `WARNING (light TBC): …` lines (pins could not be isolated; scanner not running) and `Fire pin disable failed (…) - fire pins may NOT be isolated!` appear — the pending pin-disable failure outranks the scanner, so `Scanner not running while arming or armed - disarmed (fail safe)!` is **not** logged. `Arm state: Inactive (uptime … ms).` also appears, from the disarm the fail-safe applies. Treat the pins as possibly live.
- `serviceScanHealth()`'s once-a-second retry can itself take the scanner down (it stops a scan running at the wrong cadence, then the start and its fallback both fail: `Scanner fallback restart also failed: … - scanner is DOWN!`). While arming or armed that is a scanner loss like any other and fails safe to Inactive with the warning — a disarm with no command, not a firmware fault in the fail-safe.
- **Forcing scanner loss is host-tested only** (`tests/test_arming_sequence.cpp`, `tests/test_detection_engine.cpp`). There is no bench recipe for making `bt_le_scan_start()` and its fallback both fail on demand, so the scanner-loss log lines above are not expected to be seen on the bench; do not add a firmware fault-injection hook to provoke them. The scanner-side loss latch itself (`CommandScanner::TakeScanLost()`, `src/command_scanner.cpp`) and its wiring into `App` (`src/app.cpp`) have no host test of their own — they are verified by code review, not by `tests/test_arming_sequence.cpp` or `tests/test_detection_engine.cpp`, which exercise the arming/detection side of the fail-safe against a mocked scanner state, not this class.
- A nearby advertiser flooding random 128-bit UUIDs is an RF-jamming-class attack on the 8-entry candidate queue, not just noise: none of the garbage counts towards the lockout (§6.4 of `docs/tan-scheme.md`), but if it arrives faster than `serviceCandidates()` can drain it, genuine candidates get dropped. Run a flood test (an advertiser cycling random 128-bit UUIDs at a high rate) and check for `Candidate queue full - N adverts dropped!` in the log; confirm a genuine command still lands once the flood stops.

## 5a. Command types (plan 2026-09-14) — do this first on the new build

1. [x] Flash with `--recover`, provision the clock.
2. [x] Inactive, Arm page Send Armed → rapid flash; RTT `Command slot 1 n X: Arm, minute M.` and `Applied:` shows the **stored** settings (not app defaults).
3. [x] Armed, Send Armed again → rapid flash replay; RTT `Armed: Arm from slot 1 n X changes nothing - replaying Armed.`; still armed (tap: fires).
4. [x] Armed, Send Disarmed → slow flash; the app prompt appears with the fault-finding text; press Disarmed — open settings.
5. [x] Settings page: sliders at defaults; Send → single blink; LED B simulates at those settings.
6. [x] Restore defaults resets the sliders; nothing is sent until Send.
7. [x] Back → Arm page shows Armed. Send → rapid flash; RTT `Applied:` shows the settings from step 5.
8. [ ] Inactive, Send Disarmed → slow flash replay, LED B stops if tuning.
9. [ ] Prompt "Not seen" stays on the Arm page, and Settings is unreachable without a confirmed disarm.
10. [ ] Turn Bluetooth off on the Mac: Send is disabled and the Arm page shows "Bluetooth is off." (the advertising-error path — "Not sent: …", no countdown, no dialog — is covered by host tests in `class_app/test/advertiser_test.dart`, not exercised here).
11. [ ] Old-app regression: none needed (nothing deployed); a `0x02` command from an old app build is silent, but its rotating ID still matches (the ID does not depend on the protocol version), so each one counts as an authentication failure toward the 20-failure lockout — make sure no old app build is on a bench phone.

## 5b. Disarmed test mode (plan 2026-09-14)

RTT expectations below are the engine's log texts as implemented — see
`App::OnDetectionEvent` and the Detection met/cleared and Output lines in
`App::Run()` (`src/app.cpp`).

1. [x] Flash **without** `--recover` (keeps `access/v1` and the stored settings, so
   the app's slot stays in sync with the device's sequence window - a `--recover`
   flash erases them, forcing a slot change or a wait for the 04:00 rollover per
   the bench log below), provision the clock. With no command sent, tap the device
   three times: LED B lights on the third tap (`Detection met (test) - LED B
   on.`), at the settings already stored from boot - no Settings command is needed
   to start the test. **This is the new-image check**: the old image held the
   ADXL in standby while Inactive and would not react to any tap here, so LED B
   lighting on the third tap with nothing sent proves the new image is running.
2. [ ] Disarm (Arm page, Send Disarmed): slow flash, then the test restarts from
   zero. Count the restarts: the next tap after the disarm logs `Activation 1 of
   N.`, not a continuation of whatever was counted before.
   - (a) [ ] Disarm while shaking the device continuously: the loop-mode
     bootstrap waits for AWAKE to clear before returning, so LED A's slow flash
     can arrive late - up to about 8 s at the default 5 s inactivity period. Do
     not resend before about 10 s on the strength of a missing acknowledgement.
3. [ ] Settings page: 1 activation, 30 s delay, Send (single blink). Tap once: LED
   B lights only after about 30 s; RTT shows `TEST trigger pending: LED B in 30
   s.` then `TEST delay elapsed - LED B on.` - never `TRIGGER PENDING`. No
   `Scan cadence now CONTINUOUS` or fast-scan line is logged - continuous scan and
   the PM lock are armed-only, so a long test delay costs no extra battery.
4. [ ] Long cooldown: Settings page, activations 2, cooldown 600 s (10 min),
   Send. Tap once (`Activation 1 of 2.`, `Cooldown started: 600 s.`), then Disarm.
   The next tap logs `Activation 1 of 2.` immediately - no waiting out the
   cooldown.
5. [ ] **SAFETY, arm mid-test** (activations 3, cooldown 8 s, delay 0):
   - (a) [ ] Tap twice (`Activation 1 of 3.`, `Activation 2 of 3.`), Arm page Send
     Armed (rapid flash), tap once: no fire, RTT `Activation 1 of 3.` - the armed
     session started from zero regardless of the count in progress.
   - (b) [ ] Tap once (cooldown now running), Arm immediately, tap once:
     `Activation 1 of 3.`, no fire.
   - (c) [ ] Settings page: delay 30 s, activations 1, Send; tap once
     (`TEST trigger pending: LED B in 30 s.`); Arm page Send Armed within the 30
     s; leave the device untouched past 30 s: no fire - the pending test delay
     never reaches the armed output.
   - (d) [ ] Shake the device continuously while sending Arm: no fire until
     motion stops and a fresh, complete edge finishes the count (`Activation 1 of
     3.` logs only once AWAKE has cleared and reasserted after arming).
   - (e) [ ] Arm while LED B is lit (a live test detection, or held by a pending
     test delay): no fire; the next count starts at `Activation 1 of 3.`, not a
     continuation of the test in progress.
6. [x] Armed trigger fires once (`Output ASSERTED`, fire GPIOs and LED B for
   about 5 s), then `Output cleared` and `Trigger complete - latched Inactive.
   Re-arming needs an engineer command.`. The test resumes on its own with no
   further command: the next completed tap after that logs `Activation 1 of N.`
   and LED B lights on the next completed count.
7. [ ] Measure device current while disarmed and idle (the ADXL367 now runs
   continuously when disarmed) and compare it with the armed idle current -
   confirm the two are close, since the part is configured identically and runs
   the same loop-mode engine in both states.
8. [ ] Cold-cell boot: after a battery insert, confirm the boot log shows the
   accelerometer configured at boot - no configure-failure or retry line
   (`Accelerometer would not configure`, `Detection test could not start -
   retrying the accelerometer every N ms!`, `Failed to reconfigure the ADXL -
   retrying every N ms!`) - before the first tap.

## 5c. Arming sequence and fire-pin isolation (plan 2026-09-14)

RTT expectations below are the exact strings logged by `src/app.cpp` and
`src/output_switch.cpp` as implemented — see `App::applyCommand()`,
`App::disarmDevice()`, `App::logArmingFailure()`, `App::Run()` and
`OutputSwitch::Init()`/`Enable()`/`Disable()`.

**A voltmeter cannot tell the pin configurations apart.** A driven-low line and a
pulled-low (disconnected) line both read 0 V, and with 10 kΩ on a MOSFET gate the
RC decay is microseconds, far too fast for a meter to see. Infer the pin
configuration from the RTT lines quoted below. Use the meter only to confirm that a
fire line **is low / is not high**.

1. [x] **Boot.** RTT shows `Fire output initialised: both pins read low at boot
   and are isolated (no driver).` That line is the evidence the pins are
   disconnected; the meter only confirms both fire lines read low.
   On a failed check, expect `Fire output failed its boot check (%d) - pins
   isolated and latched faulty; booting on, but the device will NOT arm!` and
   `WARNING (light TBC): fire pins failed the boot check (%d)!`, preceded by the
   switch's own reason - `Fire gate %s read high at boot with no driver! Output is
   SAFE - the other MOSFET blocks - but redundancy is LOST!` or `BOTH FIRE GATES
   READ HIGH AT BOOT WITH NO DRIVER - THE DEVICE MAY BE FIRING!`, then `Fire output
   LATCHED FAULTY and will not assert again: %s (%d)!`. LED B plays three long
   pulses shortly after boot.
   - **Bare nRF54L15 DK:** the DK has **no pull-downs on P2.05 / P2.09**. A plain
     input with no pull floats, so the boot check may read high and latch the
     switch faulty. That is **expected on a bare DK**, not a firmware fault - fit
     10 kΩ pull-downs to GND on both pins to exercise items 2-7, which all need a
     switch that passed its boot check.
2. [x] **Arm.** Send Armed. RTT: `Arming: fire pins isolated, arming in 10 s.`
   Immediately after: **nothing on LED A or LED B for 10 s**. Tap the device
   during the window and confirm LED B stays dark (suppressed while Arming).
   The meter shows both fire lines low throughout. After 10 s, RTT shows `Fire
   pins enabled: outputs, de-energised and verified.` then `Arm state: Active -
   fire pins enabled (uptime ... ms).`, and LED A plays the rapid flash (Armed).
   The `Fire pins enabled` line - not the meter, which still reads 0 V - is what
   confirms `Enable()` attached a driver. If it ends `(NO READ-BACK AVAILABLE -
   unverified)`, record that: the gates are then driven without read-back.
3. [x] **Disarm during the 10 s.** From the same phone: Send Armed, then, while
   the Arm is still advertising, set the switch to Disarmed and Send. The app
   lets a Disarm replace an Arm that is still advertising (a new sequence
   number, never a reused one). RTT: `Arming cancelled by slot N n M.` then
   `Arm state: Inactive - arming cancelled (uptime ... ms).` LED A plays the
   ordinary **slow flash** (Disarmed, not the double blink - no armed delay was
   pending). The device never reaches Active, no `Fire pins enabled` line is
   logged, and the meter shows both fire lines low throughout.
   - **Timing near the deadline.** The armed restart at 10 s reconfigures the
     accelerometer and waits for AWAKE to clear, so it can block the main loop
     for up to about 8 s while the device is being disturbed. A Disarm heard
     during that block is acted on just after Active: RTT shows `Arm state:
     Active - fire pins enabled (uptime ... ms).` followed at once by `Arm state:
     Inactive (uptime ... ms).` That is correct behaviour, not a failed cancel.
     Judge it from those RTT lines, not LED A.
4. [x] **Arm or Settings during the 10 s.** The arming phone cannot do this step:
   the app keeps Arm waiting for its advertising window, and the Settings page is
   unreachable without a confirmed disarm. Use **a second phone on another slot**:
   phone 1 Sends Armed, then phone 2 sends an Arm (or a Settings command) within
   the delay. If no second phone is available, mark this step skipped - it is
   covered on the host by `tests/test_arm_policy.cpp` and
   `tests/test_arming_sequence.cpp`. RTT: `Arming: Arm from slot N n M ignored -
   only a disarm is accepted while arming.` (or `Arming: Settings from slot N n M
   ignored - only a disarm is accepted while arming.`). No LED, no clock trim, no
   settings applied, and the original arming still completes at its original 10 s
   deadline.
5. [x] **Disarm while Active.** With the device armed (RTT `Fire pins enabled`
   seen), Send Disarmed. RTT: `Arm state: Inactive (uptime ... ms).` and no `Fire
   pin disable failed` line; LED A slow flash. The absence of a disable failure is
   what shows both pins were driven low and disconnected - the meter only confirms
   both fire lines read low. A failed disable logs `Fire output LATCHED FAULTY and
   will not assert again: fire pin disable failed (%d)!`, `Fire pin disable failed
   (%d) - fire pins may NOT be isolated!` and `WARNING (light TBC): fire pins could
   not be isolated (%d)!`, and LED B plays three long pulses.
6. [x] **Armed trigger.** Trigger the device while armed: the fire lines
   assert (meter and/or the existing fire-output check), then RTT `Trigger
   complete - latched Inactive. Re-arming needs an engineer command.` and
   `Arm state: Inactive (uptime ... ms).` Meter: both fire lines low
   immediately afterwards.
7. [ ] **Failure path - LED B warning.** Only if a failure can be induced safely:
   for example, disconnect the ADXL367 or hold it unresponsive so the armed
   restart fails. Otherwise skip this step and note why.
   Send Armed and wait out the 10 s exit delay. Expect one of two pairs of lines.
   A failed restart logs `Arming failed at the detection restart (%d) - device
   Inactive, fire pins disabled, no acknowledgement!` with `WARNING (light TBC):
   arming failed - detection would not restart armed (%d)!`.
   A failed enable logs `Arming failed at the fire pin enable (%d) - device
   Inactive, fire pins disabled, no acknowledgement!` with `WARNING (light TBC):
   arming failed - fire pins would not enable (%d)!`.
   **LED B plays three long pulses** (700 ms on / 300 ms off for 3 s) and **LED A
   plays no rapid flash** - no acknowledgement of any kind.
   The device ends Inactive, the meter shows both fire lines low, and the test
   resumes disarmed.

## 5d. Scan reliability and Send/Stop (plan 2026-09-14)

1. [x] After flashing, confirm the boot log shows `Passive scan started: 100 ms
   window every 5970 ms.`
2. [ ] Mac: 10 Sends to the device. Count how many are heard at the first or
   second scan (RTT `Command slot ... n ...` or LED A's pattern). Expect nearly
   all - `tools/scan_phase_check.py` reports zero misses for 5970.000 ms against
   a steady 187.5 ms advertising interval, and about 1.4 % with 0-10 ms advDelay
   jitter (`--jitter-ms 10 --jitter-centred`, amendment §2), so an occasional
   whole-command miss in 10 Sends is within the model; several is not.
3. [x] Arm, then within the 10 s exit delay: press **Stop**, set Disarmed, **Send**.
   Expect `Continuous scan: arming exit delay.` and `Scan cadence now
   CONTINUOUS.` logged when the Arm was accepted, the cancel heard within about
   a second of the Disarm advertising, and `Scan cadence now duty-cycled.` once
   arming is cancelled.
4. [x] Let an arming complete instead of cancelling it: once Active, confirm the
   cadence has returned to duty-cycled (`Scan cadence now duty-cycled.`) -
   continuous scan covers the exit delay only, not the armed state itself.
5. [ ] Press **Stop** during an in-flight Send: the app's advert stops at once
   rather than running the full 30 s; with the observer tool
   (`tools/uuid_observer`) running, confirm the UUID stops appearing.
6. [ ] Optional, with the observer running: watch for the previous payload
   being re-broadcast for a second or two at the start of the next Send (see
   the 2026-09-14 bench log entry below) - harmless, documented in
   `docs/superpowers/specs/2026-09-14-scan-reliability-amendment.md` §5.
7. [ ] Production Android phone: run `tools/uuid_observer` while the class app
   Sends from that phone (foreground, release build) and measure its real
   advertising interval I from consecutive same-UUID timestamps. If I is longer
   than the 100 ms window, check it with `python3 tools/scan_phase_check.py I
   --jitter-ms 10 --jitter-centred` (the default period, 9552 units = 5970.000
   ms, is used automatically; a steady PASS alone is not a guarantee).
   Record I and the script's miss fraction and verdict here; a FAIL is a period
   problem, not a phone problem - re-run `--sweep` to see whether any period
   passes against this interval together with the rest of the default set
   before concluding it cannot be covered (amendment §2).
8. [ ] **Production-configuration gate — before any production build.** Confirm
   the bench-only options are off in the build actually being released:
   `grep -E 'CONFIG_MFS_(SCAN_DIAG|DEBUG_LED)' build/class_mfs_1/zephyr/.config`
   must show both as `# CONFIG_... is not set` (or `=n`), never `=y`. Neither may
   ship enabled — the bench `prj.conf` currently sets both to `y`, so a production
   build needs them turned off explicitly.

## 5e. Owner decisions — no scanner/no arming, foreground-only sending (plan 2026-09-14)

1. [ ] **No scanner, no arming is not bench-inducible.** Forcing the scanner down
   on a running device (to exercise `ArmingActions::ScannerRunning()` returning
   false) has no safe bench trigger - it is **host-tested only**, covered by
   `tests/test_arming_sequence.cpp` (BeginArming refused while the scanner is
   down; the fail-safe path at the exit-delay deadline). Mark this item
   host-tested-only rather than attempting to induce it on the bench; do not
   invent a way to stop the scanner from the app or RTT to force this path.
2. [x] **App foreground guard.** Arm page, **Send** an Arm; while it is
   advertising, switch away from the class app (Home button / Cmd-Tab to
   another app, not just another window). Expect the advert to stop at once -
   confirm with the observer tool (`tools/uuid_observer`) that the UUID stops
   appearing - and the page to show "Advertising stopped - keep the app open
   while sending." Send is disabled until the app returns to the foreground.
   **On macOS**, clicking another window so the class app's own window becomes
   inactive (but the app is not hidden) must **not** stop the advert - that is
   the `inactive` lifecycle state, which the app is required to treat as still
   sending (amendment §6).

## 5f. FIRE command (plan 2026-09-15, spec `docs/superpowers/specs/2026-09-15-fire-command-amendment.md`)

> **Superseded 2026-11-24** by §5n: FIRE now fires at once, with no countdown and no
> confirmId burst; a Disarm or scanner loss cancels it before it asserts only when its
> supply was already up (a pending trigger delay) — otherwise it asserts in the announce tick.
> Items 1–6 below describe the old firmware and cannot pass on it; item 7 (Arming
> FIRE ignored) still holds, minus the countdown.

1. [ ] **Armed FIRE fires after 10 s.** Arm the device; send FIRE from a slot.
   Expect the confirmId burst (§5f.6), then the fire pins assert at the 10 s
   mark and the device latches Inactive, exactly as a motion trigger does.
2. [ ] **Disarm during the 10 s is refused.** Send FIRE while Active, then
   Disarm within the countdown. RTT: `Disarm ignored during fire countdown.`
   The device still fires at the original 10 s deadline - this is the one
   command the always-fail-safe rule does not apply to (spec §4).
3. [ ] **Scanner unplugged during the 10 s - still fires.** Send FIRE, then
   remove the antenna or otherwise stop the scanner during the countdown (see
   §8's note on scanner-loss being host-tested only if there is no safe bench
   trigger). The countdown must not abort or fail-safe on the scanner loss;
   the fire pins assert at 10 s regardless.
4. [ ] **Fire-switch fault injected during the 10 s - aborts, disarms, warns.**
   Send FIRE while Active, then induce a fire-path hardware fault during the
   countdown (per §5c.7's method, if one can be induced safely). Expect the
   countdown to abort, pins isolated, the device disarmed, and `signalWarning()`
   plays (three long pulses on LED B) - no confirmation of firing is sent.
5. [ ] **Disarmed FIRE - LED B only, pins never move.** With the device
   Inactive, send FIRE. The same 10 s countdown and confirmId burst run, but
   the "detonation" shows on LED B only. Scope or meter the fire lines
   throughout: they must never move.
6. [ ] **ConfirmId burst seen by the app/observer.** For both the armed and
   disarmed cases above, confirm the app (or `tools/uuid_observer`) sees the
   authenticated `confirmId(n, 0x01)` burst in the first few seconds of the
   countdown - a short burst of adverts, not a continuous one, and not before
   FIRE is accepted.
7. [ ] **Arming FIRE ignored.** Send Arm, then within the 10 s exit delay
   (arming, not yet Active), send FIRE from another slot. Expect it logged and
   ignored - no confirmation, no countdown, no LED - and the original arming
   still completes at its own 10 s deadline.

## 5g. nRF21540 FEM in the main firmware (2026-11-12, `docs/power-budget.md` §5)

- [ ] 1. Boot is clean with the FEM declared: no MPSL/FEM error, `Passive scan started` as before.
- [ ] 2. Commands are heard at range: Arm and Disarm from the phone at 20 m+, board on the ground.
- [ ] 3. Idle current on the PPK II over 10 min: expect ~117 µA at 3.0 V (was 68–75 µA without the LNA).
- [ ] 4. ~~FIRE confirmation burst still received by `tools/uuid_observer` (now +10 dBm through the PA).~~ Superseded 2026-11-24: the confirmation burst is retired; use an event report (§5n.1) instead.

## 5h. Three-LED indication (2026-11-12, spec `docs/superpowers/specs/2026-11-12-three-led-indication-design.md`)

Every step holds in a production build too - no LED differs between builds.

- [ ] 1. **Red polarity first.** After boot, red (LED1, P2.02) is **dark**. If it is lit, the polarity is wrong: stop and fix `led-red-gpios` in the overlay before going on (wrong polarity lights red throughout Armed).
- [ ] 2. Boot: green **steady**, red and orange dark. No orange (boot does not set the device-disarmed latch). Move the device past its activation count: still only green - no simulated red before the time sync.
- [ ] 3. Provisioner time sync: orange **triple**, then green **flashes 500 ms on / 2500 ms off**.
- [ ] 4. Settings, then Disarm: orange triple each, green flash resumes.
- [ ] 5. Arm while a triple is still playing: **red steady at once** for the 10 s exit delay, then red **flashes** ~3 s, then every LED dark.
- [ ] 6. Armed, send Arm (or Settings): red flash replays; nothing else changes.
- [ ] 7. Disarm within 3 s of arming completing: the red flash **stops at once**, the orange triple plays, then green.
- [ ] 8. Armed trigger (motion past activations/delay): output fires; afterwards orange **steady** and stays on. A failed-authentication or replayed command leaves it on; the next accepted command (any type) clears it.
- [ ] 9. Arm refused on receipt (scanner stopped): orange steady ~3 s, then green. No red. Arming that fails at the END of the exit delay (e.g. a battery that cannot hold 3.2 V for the fire supply): red for 10 s, then orange **stays on**; a Disarm from the app turns it green.
- [ ] 10. Disarmed test trigger: red lights for the would-be output window (~5 s), green dark meanwhile; RTT `Detection met (test).`
- [ ] 11. Disarmed rehearsal FIRE: red for its assertion window, at once (no countdown since 2026-11-24). Then a rehearsal FIRE immediately followed by an Arm: **no** simulated red during Arming or Active.
- [ ] 12. Battery-test build (`CONFIG_MFS_BATTERY_TEST=y`): green is the liveness blink only; with `CONFIG_MFS_BLINK_MS=0` green never lights.

## 5i. Fire supply on demand (2026-11-14, spec `docs/superpowers/specs/2026-11-14-fire-supply-on-demand-amendment.md`)

On the bench unit the fire pins drive LEDs; use an e-match only where noted.

- [ ] 1. Arm: RTT `Fire supply raised: boost 3300 mV, VOUT ... mV.` once at the end of the exit delay, then Active. Measure VOUT armed: equal to the battery voltage (pass-through, 2.2 V idle target), **not** 3.3 V.
- [ ] 2. PPK2 (ammeter), armed, settled, 60 s window: the boost switching spikes between scans are gone or sparse; average down from ~161 µA towards ~120 µA. Record it in `docs/power-budget.md`.
- [ ] 3. Armed trigger with a delay: VOUT rises to 3.3 V when `TRIGGER PENDING` logs, the output asserts at expiry, then disarm (orange latch) and VOUT returns to battery voltage (pass-through).
- [ ] 4. Armed trigger without a delay (delay 0): the output asserts ~300–400 ms after detection, once the report burst is over (2026-12-01); VOUT is 3.3 V at assertion. With an e-match: it fires.
- [ ] 5. Live FIRE: VOUT rises at once, under the fired report's burst (no countdown since 2026-11-24), the output asserts ~300–400 ms after the FIRE, once the report burst is over (2026-12-01), then VOUT returns to battery voltage. Rehearsal FIRE (disarmed): VOUT never rises.
- [ ] 6. Disarm during an armed delay: VOUT returns to battery voltage with the pins disabled.
- [ ] 7. Optional, with a depleted cell that cannot hold 3.2 V boosted: arming is refused at the battery test (orange stays on, as §5h.9). Fire-anyway at fire time is a code path only: not bench-forced.
- [x] 8. **126.7 µA, 2026-11-14** (MFS1-1126-00006, 60 s window, armed; `docs/power-budget.md`). PPK2 (ammeter, CR123A), armed, settled, one full scan period: ~0.8 mC per scan with a flat ~7.6 mA plateau (not pulses), average ~140 µA. Record in `docs/power-budget.md`.

## 5j. Arming failure codes (2026-11-14, spec `docs/superpowers/specs/2026-11-14-arming-failure-codes-amendment.md`)

- [x] 1. **Plain flash keeps NVS and takes — FAILED 2026-11-14.** `west flash` without `--recover` (now `--keep-nvs`) on MFS1-1126-00006: programmed and verified, but the RTT buffer showed the OLD firmware still running, and after `nrfutil device reset` and a J-Link `r`/`g` the new image wrote nothing to RTT before the board lost power. `--recover` restored as the default. To investigate: whether the image boots after a full power cycle; erase mode; whether the nRF54L05 needs `--erase`-style handling of UICR (`nfct-pins-as-gpios`). **Likely cause (2026-11-15, not yet confirmed — keep open):** the nPM2100 boot monitor power-cycling the board every ~10.5–11 s while no running app stops it, with each nRF54L cold boot re-locking the debug port — the same cause that broke `flash_device.sh`'s separate recover/provision/program calls on the MFS board; the script now runs them as one nrfutil batch (§5l.15).
- [x] 2. **Seen 2026-11-14 (owner):** MFS1-1126-00006 after a `--recover` flash, iPhone slot 3 at n 17 - orange rapid flash, nothing acted on. Still to check: the RTT line, once-per-n, and silence while armed. **Counter mismatch.** Flash a device whose slot has 17-63 Sends today, sync the clock, send Arm: orange **rapid flash** ~5 s, RTT `Counter mismatch: slot ... ahead of the window ... not acted on.`; the device stays Inactive. The same Send's continued advertising shows nothing more (once per n); a new Send flashes again. While armed: RTT `Counter mismatch not shown`, no LED.
- [ ] 3. Arm from a fresh slot or device right after: accepted as normal (the mismatch changed nothing).
- [ ] 4. **Low battery.** With a cell that cannot hold 3.2 V boosted (or the pass-through diagnostic build): Arm → red 10 s → orange steady 3 s → orange **slow flash** (1 Hz) that stays; RTT `Low battery - arming refused.` A Disarm from the app clears it to green.
- [ ] 5. A rapid flash while the slow flash is latched: the rapid flash plays, then the slow flash resumes.

## 5k. Scan period 7245 ms, FEM power model 5 s (2026-11-14)

- [x] 1. RTT at boot: `Passive scan started: 100 ms window every 7245 ms.` (MFS1-1126-00006/7, 2026-11-14)
- [x] 2. **103.4 µA, 2026-11-14** (MFS1-1126-00007, 60 s, armed, debugger unplugged and power-cycled; `docs/power-budget.md`). PPK2 (ammeter, CR123A), armed, settled, 60 s: scan bursts ~7.25 s apart, the small power-model spikes 5 s apart (were 2 s); average ~106 µA (was 126.7 µA). Record in `docs/power-budget.md`.
- [ ] 3. Command reliability from each phone (iPhone, Mac, the production Android once available): 20 Sends each, Arm/Disarm alternating, all heard within one 30 s Send. Re-run `tools/scan_phase_check.py` with the Android's measured interval.

## 5m. FEM in GPIO-only mode (2026-11-16, `docs/power-budget.md` §5.1)

- [ ] 1. After flashing the fix, RSSI of the device's transmit at 20 cm is within a few dB of −40 dBm on the iPhone (nRF Connect). Use an event report (§5n; an nRF Connect scan shows its burst — the FIRE confirmation burst this item first named is retired) or the hub's `rssi` on the daily report; the `../link_beacon` GPO build is the bench reference (−40 dBm on the Drawer Master).
- [ ] 2. The hub receives MFS1-1126-00007's 03:00 daily report from the shed once 00007 carries the fix (trial tag build).
- [ ] 3. Commands still heard as before (LNA unchanged): 10 Arm/Disarm Sends from the iPhone at the usual distances.
- [ ] 4. PPK2, armed, 60 s: the 5 s power-model spikes are gone; average at or slightly below 103.4 µA.

## 5l. Keys in the KMU and the fleet debug lock (2026-11-15, design `docs/superpowers/specs/2026-11-15-kmu-keys-and-debug-lock-design.md`)

- [ ] 1. **First key-test DK run is `--unlocked` — STOP if it fails.** `MFS_DEV_ID=1057755043 tools/flash_device.sh <dk serial> --unlocked` with the DK's own `secrets/<serial>.conf` (throwaway keys). RTT: `DEBUG PORT UNLOCKED - not for the field!`, then the boot key check passing — `Device 0x... ready. Clock INVALID until a provisioner time sync.` and no `Device keys missing or unusable`; no orange 3 s warning at boot.
- [ ] 2. **Logs hold no key — STOP if any count is non-zero; before any fleet key is provisioned.** Straight after item 1 (the first real provisioning), count both key hex strings in nrfutil's and J-Link's logs, never printing them (the owner runs this; agents never read `secrets/`):
  `grep -r -c -i -F -f <(sed -nE 's/^CONFIG_MFS_(DEVICE_SECRET|PROVISION_KEY)="(.*)"$/\2/p' secrets/<dk serial>.conf) ~/.nrfutil/logs /opt/nordic/ncs/toolchains/*/nrfutil/home ~/Library/Application\ Support/SEGGER ~/Library/Logs 2>/dev/null | grep -v ':0$'`
  prints nothing. Record the directories searched (add any J-Link log file configured in J-Link settings).
- [ ] 3. **The key-check failure — STOP if it fails. DK ONLY (no PMIC):** on an MFS board these separate calls hit the boot-monitor power-cycle trap (§5l.15) — do not run them there. `nrfutil device recover --serial-number 1057755043` (erases the KMU), then program the same unlocked image without provisioning: `nrfutil device program --firmware build/merged.hex --serial-number 1057755043 --options chip_erase_mode=ERASE_RANGES_TOUCHED_BY_FIRMWARE,verify=VERIFY_READ`, then `nrfutil device reset --serial-number 1057755043`. RTT: `Device keys missing or unusable in the KMU (...)` and `WARNING (light TBC): device keys missing or unusable - commands refused (...)`; the orange LED steady for 3 s at boot; a Disarm from the app gives no orange triple.
- [ ] 4. **Only then the locked run.** `MFS_DEV_ID=1057755043 tools/flash_device.sh <dk serial>`. The script ends `Debug port verified locked (protection-get: All).`; RTT is unavailable. Record `protection-get`'s actual locked output line: the script reads only the value after `status value:` on the `access status` line (real unlocked output 2026-11-15: `access status: Debug access is enabled (status value: None)`) — fix the parse if the locked line differs.
- [ ] 5. ~~If protect fails, check `protection-get` before re-running.~~ Superseded 2026-11-15: `protection-set All` now runs inside the batch, before the reset, so the new firmware has not locked the port yet; a failed batch means re-run the script.
- [ ] 6. `nrfutil device recover --serial-number 1057755043` unlocks it (keys gone).
- [ ] 7. Does `protection-set All` also need `SecureRegions` on this SoC? (Confirm `protection-get` covers Secure AP-Protect.)
- [ ] 8. Does the batch's `reset --reset-kind RESET_PIN` work straight after its `protection-set All`, on a just-locked chip? If it does not, the script now says so itself: when `batch_end`'s error names the reset and the diagnostic `protection-get` reports All, it prints "programmed, provisioned and locked; only the reset failed — power-cycle the board and do the end-to-end check (sync + Disarm)". If that happens on every run, move or drop the reset step.
- [ ] 9. mbedTLS heap 2048 B with KMU keys: the boot key check passes (a heap failure reads as -ENOKEY).
- [ ] 10. **First fleet device (not 00007; real nRF54L05 silicon):** run the script; sync the clock from the app and send one Disarm: after the sync the green LED changes from steady to 500 ms on / 2500 ms off, and the Disarm gives the orange triple. An orange 3 s warning at boot, or no confirmation, means re-run the script.
- [ ] 11. The rest of the fleet, one at a time, the same sync and Disarm check.
- [ ] 12. Delete old `build/` directories that held Kconfig keys.
- [ ] 13. Owner: copy the bench identity from `credentials.conf` into `secrets/MFS1-0926-00001.conf` (agents never read either file), then flash the bench unit through the script.
- [ ] 14. MFS1-1126-00007 stays on tag `trial-00007-2026-11-14` until the trial ends, then is reflashed through the script.
- [ ] 15. **One batch on the MFS board (2026-11-15).** The separate recover / x-provision-keys / program calls failed on the MFS board (boot monitor power cycling ~11 s, cold-boot re-lock). Run by hand as one batch (recover → program `ERASE_NONE` → x-provision-keys → reset `RESET_PIN`) it worked: the app booted, stopped the boot monitor, and the KMU boot key check passed; `protection-get` on the unlocked chip: `access status: Debug access is enabled (status value: None)`. Still to run: the script itself `--unlocked` on J-Link 853003346, then locked (with `protection-set All` inside the batch, before the reset), recording the locked `protection-get` line. **When the board is already cycling** (after a failed run), the whole batch must finish inside one ~11 s window: record the `Device batch completed ... in N s` time the script prints on the first run (the manual batch took ~4 s by nrfutil's log). Also record the shape of the `nrfutil --json` NDJSON on a failure if one occurs (the script relies on `type`, `batch_end` `data.error`, and the `batch_update` `operationId` / progress `description` — §5.5 of the design).
- [ ] 16. **Batch file holds no key — on the first real run.** The harness's batch-file check is dry-run only. Build one real batch by hand with a FAKE key file (`printf '%s\n%s\n' <fake> <fake> | sh tools/kmu_key_file.sh /tmp/x/k.json 100 102`, then `nrfutil device x-provision-keys --key-file /tmp/x/k.json --x-family nrf54l --x-append-batch /tmp/x/b.json`, no serial number) and `grep -c -i -F <fake key> /tmp/x/b.json` — expect 0 (done once in an agent scratchpad 2026-11-15: 0; repeat on the bench machine's nrfutil).

## 5n. Event reports (2026-11-24, design `docs/superpowers/specs/2026-11-24-event-reports-design.md`)

Flash the bench unit with `tools/flash_device.sh <serial> --unlocked` (RTT needed; a real
flash, so the report generation is non-zero). Until the hub and the Network Manager
stand-in exist, watch the air with `tools/uuid_observer` on a second DK: it cannot decrypt
a report, so these items check **when** and **how many** — a burst of ~12 identical
random-looking 128-bit UUIDs ~20–30 ms apart (300 ms since 2026-12-01), one UUID per report, a new UUID for
the next report — and RTT gives which (`Report <event> sent (r N).`). Decoding each
event end to end (MFS → hub → NM → CLASS broker), a bridge outage and the NM's
generation handling are checked with the hub and NM plans. Every report needs **no**
clock sync. RTT at boot: `Event reports ready: generation N, counter from 0.`

- [ ] 1. **Arm → one report on Active.** Send Arm: nothing on air during the 10 s exit delay; then one burst as the device reaches Active (~10 s after the Arm), RTT `Report activated sent`. A refused arming (scanner, battery) sends nothing.
- [ ] 2. **Disarm → one report.** From Active, send Disarm: one burst, `Report deactivated sent`. A Disarm while Arming (cancelling the exit delay) or while Inactive sends nothing.
- [ ] 3. **Armed motion → report, then fire after the whole burst (~300–400 ms).** Logic analyser on FIRE_1 and on the radio (the FEM's TX_EN, P1.09, marks each advert). Delay 0: the burst starts, the fire supply's 100 ms settle overlaps it, FIRE_1 rises after the burst's last advert, ~300–400 ms after its first (RTT `Report fired from motion sent` timestamp against the rising edge). With a delay: FIRE_1 rises ~300–400 ms after the delay's expiry, the supply already up. Then the device latches Inactive and **no** `deactivated` report follows.
- [ ] 4. **Armed FIRE → report, then fire ~300–400 ms after the command.** RTT `FIRE received ... LIVE`, then `Report fired from command sent`, `Fire supply raised`, and FIRE_1 rises ~300–400 ms after the FIRE's RTT line (was 10 s; ~100 ms until 2026-12-01). No `deactivated` afterwards.
- [ ] 5. **Disarmed FIRE → red LED, no advert.** With the device Inactive, send FIRE: red for its assertion window at once, `rehearsal` in RTT, the fire lines never move, and `uuid_observer` sees **nothing** from the device. Repeat while Arming: FIRE ignored, nothing on air.
- [ ] 6. **Switches off → no reports.** While Inactive, send Settings with all four report switches off (app's second settings page; byte 6 = `0x0F`). Repeat items 1–4: the device behaves the same, but `uuid_observer` sees nothing and no `Report ... sent` line appears. Item 3 and 4's fire then asserts without waiting for a burst (the supply settle only). Then switch each back on, one at a time, and check only that event comes back. A power cycle keeps the switches (`params/v1`).
- [ ] 7. **Disarm inside the ~300 ms window cancels the fire (best effort).** Hard to hit by hand: with a delay set, time a Disarm (phone already advertising it) to land on the scan just before the delay's expiry, or repeat until one lands inside the window between `Report fired from motion sent` and the assertion. Expect FIRE_1 never to rise, then `Report deactivated sent` (the fired report already went out, but the output never asserted). Record whether the window was hit; failing to hit it is not a failure.
- [ ] 8. **Low battery while armed → one report.** Bench supply in place of the cell at 2.6 V (the boost still reaches 3.3 V for the arming battery test; if it refuses arming, raise to 2.65 V). Arm: the battery is read after the battery test (`Battery ... mV.` if it changed), then on Active `Report activated sent` and, once the radio is quiet, `Report low battery sent`. Disarm and re-arm at the same voltage: `activated` again but **no** second `low battery`. Reset the warning (a power cycle, or an arming at ≥ 2.8 V, whose post-test read clears it), then arm at 2.6 V again: `low battery` once more. Disarmed at 2.6 V: nothing is sent until the device is next Active.
- [ ] 9. **Generation bump.** Note `CONFIG_MFS_REPORT_GENERATION` in `secrets/<serial>.conf` (owner — agents never read `secrets/`; that one line holds no key). Run `tools/flash_device.sh <serial> --unlocked` twice: the script prints `Report generation: N -> N+1` each time and the file holds N+2 afterwards; RTT `Event reports ready: generation N+2, counter from 0.`; item 1 still sends. `--build` or `--dry-run` prints `(not saved)` and leaves the file alone.
- [ ] 10. **Generation 0 sends nothing.** A plain `west build` cannot show this: its `CONFIG_MFS_DEVICE_ID` is empty, so `initAccess()` stops at `Device ID missing or malformed` before the key check and before reports are set up; a script build always carries a non-zero generation. So build the gap by hand, key-test DK only (no PMIC). First run `MFS_DEV_ID=1057755043 tools/flash_device.sh <dk serial> --unlocked` (provisions its KMU). Then write a bench conf holding **only** the two non-secret identity lines the script derives — `CONFIG_ALC_DEVICE_SERIAL="<dk serial>"` and `CONFIG_MFS_DEVICE_ID="<its 8-hex ID>"` (owner copies them; agents never read `secrets/`) — and **no** `CONFIG_MFS_REPORT_GENERATION`, so it stays 0. Build as the script does, `west build -b nrf54l15dk/nrf54l05/cpuapp -p always -- -DEXTRA_CONF_FILE="<bench conf>;debug-unlocked.conf"`, check `build/*/zephyr/.config` shows the ID, `CONFIG_MFS_REPORT_GENERATION=0` and `CONFIG_MFS_DEBUG_UNLOCKED=y`, and program it with §5l.3's `ERASE_RANGES_TOUCHED_BY_FIRMWARE` command, which keeps the KMU. RTT: the boot key check passes (no `Device keys missing`), then `Report generation 0 - event reports disabled (flash with tools/flash_device.sh).`; items 1–4 act as usual but nothing goes on air. Re-run the script afterwards.
- [ ] 11. **A FIRE cut short never re-fires on a quick re-arm.** Every path to Inactive cancels a live FIRE window (host test `testScannerLossCancelsLiveFire`). The bench cannot force a scanner loss (§8 — do not add a hook), and a Disarm takes the same `RestartDetection(false)` path, so exercise it with a Disarm. The default hold period (`CONFIG_MFS_ADXL_INACTIVITY_SECS`, 5 s) is shorter than the 10 s exit delay, so the window has always ended before a re-arm can reach Active: build with `--extra-conf` holding `CONFIG_MFS_ADXL_INACTIVITY_SECS=30` (bench only). Armed FIRE; when FIRE_1 rises, send Disarm at once (pins isolated, `deactivated` **not** sent — the device fired), then Arm straight away. On Active (~10 s later, inside the old 30 s window) FIRE_1 must **stay low** and only `activated` is sent. Reflash the normal image afterwards.
- [ ] 12. **A FIRE cancelled before it asserts reports fired, then deactivated (best effort).** Since 2026-12-01 every fire waits ~300 ms for its burst, so a Disarm can land in that window whether or not the supply was already up. Send FIRE to an armed device with a Disarm already advertising from a second phone, so it is heard in the ~300 ms between the FIRE's report and the assertion. If the window is hit: `Report fired from command sent`, FIRE_1 never rises, then `Report deactivated sent`. If the Disarm lands after the assertion: the device fired (FIRE_1 rose and fell) and no `deactivated` follows. Record which was seen.
- [ ] 13. **Fired report at +20 dBm (2026-11-24, design `docs/superpowers/specs/2026-11-24-fire-report-power-design.md`).** (a) Hub `rssi` of a fired report is ~10 dB above an activated report from the same position (40 cm: −53 dBm baseline at +10 dBm). The first advert of a burst might go out at the previous power if the controller applies the setting late, so compare the burst's strongest or its later adverts, not only its first. (b) The fire still asserts on time, and RTT (needs an unlocked bench build, `--unlocked`) shows `Report advert at 20 dBm (controller selected N dBm).` with no `Report advert power not set`. (c) The fire-supply verify does not log a failure caused by the POUTA load; if it does, record it (the device fires anyway). (d) Logic analyser on MODE (P1.11) with TX_EN (P1.09): MODE high (POUTB) during an activated burst's TX_EN pulses, low (POUTA) only during the fired burst's. With runtime gain control MPSL splits the requested power between SoC and FEM itself, so a +10 dBm request could in principle use −10 dBm + POUTA (~110 mA instead of 38 mA) and RSSI alone cannot tell; also note the `controller selected` value logged for each burst (unlocked build). (e) After the fire, re-arm from the same position: the next activated report is back at the baseline (~−53 dBm at 40 cm), not ~10 dB above it.
  **Result 2026-11-24 (00008, generation 2, hub HUBA-1126-00001, ~40 cm):** (a) and (e) pass — activated −44/−42/−42 dBm, fired from command −31, fired from motion −33 (device still); one motion fire with the device being handled read −46 (position, not firmware). A counter jump 3 → 16 was an owner reset. (b)–(d) still open (RTT, supply verify, MODE pin).

## 9. Bench log

### 2026-09-14 — first bench session (J-Link 853003346, nRF54L05, device 0xFBACBE88)

**Passed:** §1 (after the heap fix below), §2, §3, §4. The item 3.6 04:00 rollover
was not run (it needs the board left powered overnight). Also seen early from §6:
the one-shot latch, and LED A's single blink once framed.

**Fixed on the bench:**

- **Crypto self-test failed: `HMAC key import failed: -141`.** `-141` is
  `PSA_ERROR_INSUFFICIENT_MEMORY`. PSA allocates imported key buffers from the mbedtls
  heap, which an observer-only build does not get implicitly: Drawer Master gets it
  through Bluetooth SMP. Fixed with `CONFIG_MBEDTLS_ENABLE_HEAP=y`, a 2 KB heap
  (commit `af3657f`).
- **The "settings applied" blink was invisible.** A bench build lights LED A steadily
  while Inactive, and a bare 200 ms on phase changed nothing. Every pattern is now
  framed by 300 ms of dark before and after (commit `6973c78`).

**Observations:**

- **Detection is marginal against the 30 s window.** The first time sync landed with
  only 3 s left. After a later reset the time sync needed **two** Sends. The design
  expects about 99 % per 30 s Send at a 187 ms advertising interval (spec §3), so the
  real rate looks lower. Measure it (§7) before changing `kAdvertiseWindow` or the scan
  cadence.
- **After a reset, commands are silently ignored until a time sync** — correct by
  design, but the app cannot say so. Engineer procedure: *after any reset or battery
  change, provision first.* Candidate for the screen's help text.
- **App UX (deferred, Andy):** Send always advertises for the full 30 s even when the
  device accepted in the first scan. A sliding-bar countdown until the next Send would
  help. Not to implement yet.

**DECISION NEEDED — unheard Sends can exhaust the sequence window.** Every Send reserves
a new sequence number whether or not the device hears it. The device accepts only the
next 16 per slot (`AccessControl::M_WINDOW`). More than 16 unheard Sends to one device
on one day — out of range, clock invalid after a reset, or jammed — push the app's
counter past the window, and that slot is locked out **until the 04:00 UTC key
rollover**. There is no recovery short of waiting, or using another slot. Options:

- **A.** The app refuses a new Send to the same device while the previous one is still
  advertising, or until a cool-off period has passed.
- **B.** The app counts unconfirmed Sends per device and day, warns as the count nears
  16, and refuses at 16.
- **C.** Widen the device's window (e.g. 32 or 64). This costs RAM (4 bytes × slots ×
  window for the ID table) and HMACs at each rollover, and it proportionally increases
  what a captured-ID attacker can reach.

Also flagged in `docs/tan-scheme.md` §11.


**§5 halted — Arm overwrites settings (08:03–08:25 UTC).** After re-provisioning,
two Arm Sends produced no RTT line at all (app store at `n 14`, device window from
`n 10`, clocks agree) — **not heard**, cause still open: the app starts its 30 s
countdown even if `startAdvertising` failed, so check the advert with a phone scanner
next time. A later Arm with the app's default sliders was accepted (`n 14`) and
**overwrote the device's 3 activations / 8 s cooldown with 1 / 0 s**; a following Arm
with the real settings was correctly ignored as armed (`n 15`). Arming or disarming is
therefore only safe with knowledge of the settings. **Design changed:** Arm, Disarm and
Settings become separate command types, settings only behind a confirmed disarm in the
app — `docs/superpowers/specs/2026-09-14-command-types-amendment.md`. §5 and §6 resume
on the new build.

**DECIDED (Option A, 2026-09-14) — device settings are never stored in the app.** Useful, but a lost phone
would carry every sensor's sensitivity, activations, cooldown and delay with no expiry.
Options in the amendment §4; the owner chose A. Also flagged
in `docs/tan-scheme.md` §11.

**Command-types build flashed (10:37 UTC).** First Arm Send after re-provisioning was
silent: `west flash --recover` erased `access/v1`, so the device expected slot 1 `n` 0–15
for day 256 while the app's store was at `n 26` — every Send `NotForUs`. **Never reset
the app counter to recover** (nonce reuse under the same day key). Workaround: bench app
switched to engineer slot 2 (local, uncommitted `class_app/lib/main.dart`); slot 1
recovers at the 04:00 UTC rollover. **Rule: after any `--recover` flash, change slot or
wait for the rollover.** This is a second route into the sequence-window DECISION NEEDED
above — a device-side erase, which app-side options A/B cannot help and C only partly.
§5a.2 then passed: `Command slot 2 n 0: Arm, minute 642.`, `Applied:` with the stored
(default) settings.

### 2026-09-14 — scan reliability bench session (second nRF54L15 DK, J-Link 1057733814, running `tools/uuid_observer`; MFS_1 built with `CONFIG_MFS_SCAN_DIAG=y`)

**Root cause found for unreliable commands from the Mac.** The Mac advertises at
a steady **187.5 ms** (~155 adverts per 30 s Send). With
`CONFIG_MFS_SCAN_PERIOD_MS` still at its old default of 6000 ms, 6000 ms is
exactly 32 × 187.5 ms, so every 100 ms scan window landed at the same phase of
the Mac's advertising cycle: MFS_1's `CONFIG_MFS_SCAN_DIAG` counters showed 0 or
1 adverts caught per scan, and whole commands were missed — a time sync missed
by all 6 of its scans, four consecutive Disarms (n 18–21) unheard, and Disarm
n 24 unheard.

**iPhone measured for the first time** (iOS 26.6.1, foreground, release build,
slot 3): a steady **~35 ms** advertising interval for the full 30 s, ~800
adverts per Send. MFS_1 caught 2–3 adverts in every 100 ms scan window, every
command was heard at the first scan, and a cancel sent during the 10 s exit
delay worked. This closes §7 above and the "iPhone re-measure pending" note in
`CLAUDE.md`.

**iOS re-broadcasts the previous payload.** At the start of the next Send, the
observer logged the previous advert's UUID (the time-sync payload) repeating
for about 1.7 s before the new payload appeared — a minute after the previous
advert had ended. Documented as an acceptable, explicable behaviour, not a bug:
`docs/superpowers/specs/2026-09-14-scan-reliability-amendment.md` §5.

**Fix:** `CONFIG_MFS_SCAN_PERIOD_MS` default moved to **5906 ms** (31.5 ×
187.5 ms, so consecutive scans sample opposite halves of the Mac's cycle,
instead of 32 × 187.5 ms landing on the same phase every time), and the
scanner now runs continuously for the whole Arming exit delay (§3, §5d above),
not only for an armed trigger pending. Full derivation:
`docs/superpowers/specs/2026-09-14-scan-reliability-amendment.md`.

### 2026-09-15 — merged main (scan period 5970 ms, fail safe, Send/Stop, foreground-only)

Flashed `105aa0d` **without** `--recover` (bench build: `CONFIG_MFS_SCAN_DIAG=y`,
`CONFIG_MFS_DEBUG_LED=y`). Boot: `Fire output initialised: both pins read low at boot and
are isolated (no driver).`, `Access state restored: day floor 257.` (04:00 UTC rollover since
the previous session — day keys and every slot's `n` restart at 0; app counters are per day
too, no action needed), `Passive scan started: 100 ms window every 5970 ms.`, accelerometer
configured at boot with no retry lines. Clock provisioned 06:19 UTC.

- **Mac (slot 1 today — launched without `--dart-define`; keep one slot per phone per day).**
  Arm n 0 → `Continuous scan: arming exit delay.`, `Scan cadence now CONTINUOUS.`, 17–30
  adverts/s while arming. Arm n 1 during the exit delay ignored (`only a disarm is accepted
  while arming`). n 2 never on air (stopped before start — number spent, no "Not sent", as
  designed); arming completed at +10.2 s and `Scan cadence now duty-cycled.` 3 ms later.
  Disarm n 3 disarmed the Active device, pins isolated first. Second cycle: Arm n 4, Disarm
  n 5 heard 6.1 s later — `Arm state: Inactive - arming cancelled`, cadence back to duty-cycled.
- **iPhone (release build, slot 3).** ~28 command adverts/s during continuous scanning; every
  command heard at the first opportunity. Arm n 2 → Disarm n 3 cancelled arming at +5.6 s.
  Arm n 4 → Active at +10.1 s → Disarm n 5 heard 6 s later. **Foreground-only:** Arm n 7 then
  the app was switched away — its adverts stopped ~3 s after they started (the Arm had already
  been heard, so the device armed; Disarm n 8 disarmed it). **Full armed trigger:** Settings n 9
  (3 activations, 8 s cooldown, 4 s delay) → Arm n 10 → Active → `Activation 1 of 3`, cooldown,
  `Activation 2 of 3`, cooldown, `Activation 3 of 3` → `Continuous scan: armed trigger pending.`
  → `TRIGGER PENDING: firing in 4 s` → `Output ASSERTED` → `Trigger complete - latched
  Inactive.` → `Fire pins isolated.` → Inactive. No false read-back latch on the real gates.
- **RTT Viewer** reported "Connection lost" twice; the board kept logging. Viewer-side only.
- **Ticked:** §2 boot line; §5a 1–7; §5b 1, 6; §5c 1–6; §5d 1, 3, 4; §5e 2.
- **Still open:** §5d 2 (10 Mac Sends, first-scan count at 5970 ms), §5d 5–7 (Stop observed on
  the observer; replay; production Android interval), §5d 8 production gate, §5b 7–8 (disarmed
  idle current; cold-cell boot), §5 delay/interlock and §6 items on the new flow.
