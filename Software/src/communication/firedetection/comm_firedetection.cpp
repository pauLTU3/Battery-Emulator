#include "comm_firedetection.h"

#ifndef SMALL_FLASH_DEVICE

#include <Arduino.h>
#include "../../datalayer/datalayer.h"
#include "../../devboard/hal/hal.h"
#include "../../devboard/safety/safety.h"
#include "../../devboard/utils/events.h"
#include "../nvm/comm_nvm.h"

FIRE_DETECTION_MODE fire_detection_mode = FIRE_DETECTION_MODE::OFF;

// The alarm must stay on the input this long before it counts. Keeps noise picked up on a long cable
// near the contactors and the inverter from raising a false alarm.
static const unsigned long FIRE_DEBOUNCE_MS = 300;

static gpio_num_t fire_pin = GPIO_NUM_NC;
static bool alarm_level_seen = false;
static unsigned long alarm_level_since_ms = 0;

// True while the input is at the level that means "fire".
static bool input_in_alarm() {
  const bool high = digitalRead(fire_pin) == HIGH;
  return (fire_detection_mode == FIRE_DETECTION_MODE::NO) ? !high : high;
}

static void store_fire_alarm(bool active) {
  BatteryEmulatorSettingsStore settings(false);
  settings.saveBool("FIREALARM", active);
}

bool init_fire_detection() {
  if (fire_detection_mode == FIRE_DETECTION_MODE::OFF) {
    return true;
  }

  fire_pin = esp32hal->FIRE_DETECTION_PIN();
  if (!esp32hal->alloc_pins("Fire detection", fire_pin)) {
    fire_pin = GPIO_NUM_NC;
    return false;
  }
  pinMode(fire_pin, INPUT_PULLUP);

  // An alarm survives a reboot until it is cleared, even if the input has gone quiet since.
  BatteryEmulatorSettingsStore settings(true);
  if (settings.getBool("FIREALARM", false)) {
    datalayer.system.info.fire_alarm_active = true;
    set_event_latched(EVENT_FIRE_DETECTED, 2);  // 2 = restored after a reboot
    setBatteryPause(true, false, EquipmentStop::STOP, false);
  }
  return true;
}

void monitor_fire_detection() {
  if (fire_detection_mode == FIRE_DETECTION_MODE::OFF || fire_pin == GPIO_NUM_NC) {
    return;
  }

  if (!input_in_alarm()) {
    alarm_level_seen = false;
    return;
  }

  const unsigned long now = millis();
  if (!alarm_level_seen) {
    alarm_level_seen = true;
    alarm_level_since_ms = now;
    return;
  }

  if (datalayer.system.info.fire_alarm_active || (now - alarm_level_since_ms) < FIRE_DEBOUNCE_MS) {
    return;
  }

  // Confirmed. Latch it, keep it over a reboot, and stop the power: the pause takes the current away and
  // the equipment stop makes the contactor logic open them as soon as it has fallen, or after a short
  // limit if it does not.
  datalayer.system.info.fire_alarm_active = true;
  store_fire_alarm(true);
  set_event_latched(EVENT_FIRE_DETECTED, 1);  // 1 = input triggered
  setBatteryPause(true, false, EquipmentStop::STOP);
}

bool clear_fire_alarm() {
  if (fire_detection_mode == FIRE_DETECTION_MODE::OFF) {
    return false;
  }
  // Never clear while the detector is still reporting a fire.
  if (fire_pin == GPIO_NUM_NC || input_in_alarm()) {
    return false;
  }

  datalayer.system.info.fire_alarm_active = false;
  store_fire_alarm(false);
  setBatteryPause(false, false, EquipmentStop::RESUME);
  return true;
}

#endif  // SMALL_FLASH_DEVICE
