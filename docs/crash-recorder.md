# Arcana crash recorder

The JC3636K718 displays **CRASH REPORT** after a recognized abnormal reset. Take a photo before pressing **Continue**. If the screen has dimmed, wake it with the wheel. The report stays open until dismissed. **About > Diagnostics** reopens the most recent saved report. The match still ends on restart.

Tap **Recorder ON/OFF** in **About > Diagnostics** to change whether new crashes are recorded. Starting in v0.17.10, the recorder starts off when a device has no saved preference. Your choice takes effect immediately and survives restart and wireless updates. Switching it off stops new checkpoints and hides **Test restart**. The last saved report remains available.

**Recovered LCD waits** counts display transfers that completed after a premature RTOS timeout. The counter works with the recorder off and resets at reboot. Light sleep remains enabled during battery-powered idle time.

![Illustrative simulator report with a deliberately selected LCD timeout](previews/ui-crash-report.png)

This simulator example uses a synthetic timeout. The intermittent wheel problem has no confirmed cause yet.

## Check the recorder after installing

1. Open **About > Diagnostics**, enable the recorder if it is off, and choose **Test restart**. The **Restart** button appears after the firmware completes its boot checks.
2. Tap **Restart**. The knob performs a normal software restart with a one-use marker in retained memory. Look for **RECORDER TEST** and **Restart test passed**, then tap **Continue**. The test does not write over the previous crash. A plain startup without this screen means the test did not confirm retention.
3. For an input check, start a disposable Commander match, turn slowly by one step, end the game, and repeat the test without turning the wheel or touching a life control again. The report should show the last dial input. Try a tap instead, or a swipe on the split dial, to compare.
4. To investigate a real problem, play on the same power source and face where it occurred. Compare wheel and touch at the same pace. A USB connection changes power management and can suppress light sleep.

## Reading a report

- **Reset reason** comes from the ESP32-S3. A panic, watchdog, CPU lockup or detected supply fault can trigger a report. Power-on, normal software or OTA restarts, deep sleep, USB and debug resets do not produce crash reports.
- **Stage** is the last checkpoint reached on the UI task. A crash in another task can leave an unrelated stage. LCD send or wait identifies an in-flight strip. LCD timeout records that the existing 100 ms transfer wait actually expired. Row numbers are zero-based. The numeric error is the ESP-IDF status.
- **Input** is the last dial edit, its signed delta and age at the checkpoint. A wheel batch can include several physical clicks. A long swipe can produce several edits, of which the last is shown. The player, old and new life totals, and face belong to that edit. Pending means the edit had started when recording stopped. Opponent controls can lack a local authoritative value.
- **Power and memory** show the approximate battery or external-power state, display dimming, device uptime and free internal byte-addressable heap. Battery samples can be five seconds old and memory samples one second old. Uptime wraps after about 49.7 days.
- **No retained details** means the hardware reported an abnormal reset but no matching, intact checkpoint survived. Complete power loss can look like ordinary power-on and leave no new report at all. The diagnostic display cannot recover crashes from earlier versions.

## Storage and privacy

The UI task alternates between two checksummed RTC memory slots. It does no flash writes per frame or input. At the next boot the firmware saves one report under the separate NVS key `arcana_diag/last`. On write failure the new report remains accessible until power-off and the display prompts you to take a photo. A test restart writes no crash record. No credentials, names, card data or game snapshots are collected and reports are never uploaded automatically.

The report records checkpoints. USB logging provides a stack trace for many faults. For a repeatable failure, save the USB serial output at 115200 baud through the reboot. Keep the matching firmware ELF for symbolication. The controlled restart verifies retention and navigation only. It cannot certify panic handling, loss of power or the physical display.
