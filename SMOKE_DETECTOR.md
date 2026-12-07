# Smoke detector addon

An optional dry-contact alarm input lets an external smoke detector stop the battery emulator.
Enable **Fire detection input** in Settings and select the detector relay type:

- **Off** (default): disabled.
- **NO**: the contact closes between the displayed GPIO and GND on alarm.
- **NC**: the contact opens on alarm. A broken contact wire also raises an alarm.

Use a potential-free relay contact; do not connect the detector supply voltage to the GPIO.
The input uses the board's CHAdeMO pin 2 with an internal pull-up (GPIO16 on LilyGo T-2CAN).
Boards without that pin report a missing GPIO. The pin cannot be shared with a CHAdeMO battery.
This feature is excluded from SMALL_FLASH_DEVICE builds.

A signal lasting 300 ms latches FIRE_DETECTED, requests zero charge/discharge power, and
holds an equipment stop. When GPIO contactor control is enabled, closing is aborted and
closed contactors use the existing equipment-stop logic: they open once the pause completes,
or after its existing 7 s timeout if current does not fall.
The fire latch survives reboots while detection remains enabled. Normal Resume cannot release it.

After investigating the cause and returning the detector to normal, use **Clear all events**
on the Events page. It clears the stored fire latch and releases the fire stop. If the detector
is still in alarm, Clear all events clears the other events but preserves the fire event and stop.
There is no separate Clear fire event button.

This change requests a stop through the emulator's existing battery and contactor control;
it does not add a physical disconnect to installations without controlled contactors.
