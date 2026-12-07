#ifndef _COMM_FIREDETECTION_H_
#define _COMM_FIREDETECTION_H_

#include <stdint.h>

/* How the fire detection input is wired. The input uses the internal pull-up, so a contact between
   the pin and GND is the alarm for NO, and an opening contact is the alarm for NC.
   NC is the safer wiring: a broken wire or a detector without power opens the contact and raises
   the alarm, while with NO they stay silent. */
enum class FIRE_DETECTION_MODE : uint8_t {
  OFF = 0,
  NO = 1,  // Normally open contact, closes on alarm: alarm = pin LOW
  NC = 2,  // Normally closed contact, opens on alarm: alarm = pin HIGH
  Highest
};

#ifndef SMALL_FLASH_DEVICE

extern FIRE_DETECTION_MODE fire_detection_mode;

/**
 * @brief Claim the fire detection pin and restore a fire alarm that was active before a reboot
 *
 * @return false if the pin could not be claimed
 */
bool init_fire_detection();

/**
 * @brief Debounce the fire detection input, called every 10 ms. A confirmed alarm latches the fire event,
 *        pauses the battery and holds an equipment stop, which opens the contactors.
 */
void monitor_fire_detection();

/**
 * @brief Release the fire stop for reset_all_events(). Refused while the input is still in alarm.
 *
 * @return true if the alarm was cleared
 */
bool clear_fire_alarm();

inline bool fire_detection_enabled() {
  return fire_detection_mode != FIRE_DETECTION_MODE::OFF;
}

#else  // SMALL_FLASH_DEVICE: not built for flash-limited boards

inline bool init_fire_detection() {
  return true;
}
inline void monitor_fire_detection() {}
inline bool clear_fire_alarm() {
  return false;
}
inline bool fire_detection_enabled() {
  return false;
}

#endif  // SMALL_FLASH_DEVICE

#endif
