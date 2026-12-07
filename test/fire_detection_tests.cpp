#include <Arduino.h>
#include <gtest/gtest.h>
#include "../Software/src/communication/firedetection/comm_firedetection.h"
#include "../Software/src/datalayer/datalayer.h"
#include "../Software/src/devboard/hal/hw_lilygo.h"
#include "../Software/src/devboard/safety/safety.h"
#include "../Software/src/devboard/utils/events.h"

class FireDetectionTest : public ::testing::Test {
 protected:
  class FireHal : public LilyGoHal {
   public:
    gpio_num_t FIRE_DETECTION_PIN() override { return GPIO_NUM_16; }
  } hal;
  Esp32Hal* previous_hal;
  void SetUp() override {
    previous_hal = esp32hal;
    esp32hal = &hal;
    datalayer = DataLayer();
    fire_detection_mode = FIRE_DETECTION_MODE::NO;
    reset_all_events();
    init_events();
    reset_pin_inputs();
    set_pin_input(GPIO_NUM_16, HIGH);
    set_millis64(100000);
    ASSERT_TRUE(init_fire_detection());
    monitor_fire_detection();
  }
  void TearDown() override {
    set_pin_input(GPIO_NUM_16, HIGH);
    fire_detection_mode = FIRE_DETECTION_MODE::NO;
    reset_all_events();
    fire_detection_mode = FIRE_DETECTION_MODE::OFF;
    emulator_pause_status = NORMAL;
    emulator_pause_request_ON = false;
    reset_pin_inputs();
    set_millis64(0);
    esp32hal = previous_hal;
  }
  void trigger() {
    set_pin_input(GPIO_NUM_16, fire_detection_mode == FIRE_DETECTION_MODE::NO ? LOW : HIGH);
    monitor_fire_detection();
    set_millis64(millis() + 300);
    monitor_fire_detection();
    ASSERT_TRUE(datalayer.system.info.fire_alarm_active);
  }
};

TEST_F(FireDetectionTest, DebouncesAndRejectsShortPulses) {
  set_pin_input(GPIO_NUM_16, LOW);
  monitor_fire_detection();
  set_millis64(100299);
  monitor_fire_detection();
  EXPECT_FALSE(datalayer.system.info.fire_alarm_active);
  set_pin_input(GPIO_NUM_16, HIGH);
  monitor_fire_detection();
  set_millis64(100300);
  trigger();
  EXPECT_TRUE(datalayer.system.info.equipment_stop_active);
  EXPECT_EQ(get_event_pointer(EVENT_FIRE_DETECTED)->state, EVENT_STATE_ACTIVE_LATCHED);
}

TEST_F(FireDetectionTest, ClearAllPreservesActiveAlarmButClearsOtherEvents) {
  trigger();
  set_event(EVENT_CANFD_BUFFER_FULL, 7);
  const auto before = *get_event_pointer(EVENT_FIRE_DETECTED);
  reset_all_events();
  EXPECT_TRUE(datalayer.system.info.fire_alarm_active);
  EXPECT_TRUE(datalayer.system.info.equipment_stop_active);
  EXPECT_TRUE(emulator_pause_request_ON);
  EXPECT_EQ(get_event_pointer(EVENT_FIRE_DETECTED)->state, EVENT_STATE_ACTIVE_LATCHED);
  EXPECT_EQ(get_event_pointer(EVENT_FIRE_DETECTED)->occurences, before.occurences);
  EXPECT_EQ(get_event_pointer(EVENT_FIRE_DETECTED)->timestamp, before.timestamp);
  EXPECT_EQ(get_event_pointer(EVENT_CANFD_BUFFER_FULL)->occurences, 0);
  EXPECT_EQ(get_event_level(), EVENT_LEVEL_ERROR);
}

TEST_F(FireDetectionTest, ClearAllReleasesAlarmAfterDetectorReturnsToNormal) {
  trigger();
  set_pin_input(GPIO_NUM_16, HIGH);
  monitor_fire_detection();
  EXPECT_TRUE(datalayer.system.info.fire_alarm_active);
  reset_all_events();
  EXPECT_FALSE(datalayer.system.info.fire_alarm_active);
  EXPECT_FALSE(datalayer.system.info.equipment_stop_active);
  EXPECT_FALSE(emulator_pause_request_ON);
  EXPECT_EQ(get_event_pointer(EVENT_FIRE_DETECTED)->state, EVENT_STATE_INACTIVE);
  EXPECT_EQ(get_event_pointer(EVENT_FIRE_DETECTED)->occurences, 0);
  EXPECT_EQ(get_event_level(), EVENT_LEVEL_INFO);
  trigger();
}

TEST_F(FireDetectionTest, NormallyClosedContactAlarmsWhenOpened) {
  fire_detection_mode = FIRE_DETECTION_MODE::NC;
  set_pin_input(GPIO_NUM_16, LOW);
  monitor_fire_detection();
  EXPECT_FALSE(datalayer.system.info.fire_alarm_active);
  trigger();
  reset_all_events();
  EXPECT_TRUE(datalayer.system.info.fire_alarm_active);
  set_pin_input(GPIO_NUM_16, LOW);
  reset_all_events();
  EXPECT_FALSE(datalayer.system.info.fire_alarm_active);
}

TEST_F(FireDetectionTest, ResumeCannotBypassFireAlarm) {
  trigger();
  setBatteryPause(false, false, EquipmentStop::RESUME);
  EXPECT_TRUE(datalayer.system.info.fire_alarm_active);
  EXPECT_TRUE(datalayer.system.info.equipment_stop_active);
  EXPECT_TRUE(emulator_pause_request_ON);
}

TEST_F(FireDetectionTest, DisabledInputDoesNotAlarm) {
  fire_detection_mode = FIRE_DETECTION_MODE::OFF;
  set_pin_input(GPIO_NUM_16, LOW);
  monitor_fire_detection();
  set_millis64(101000);
  monitor_fire_detection();
  EXPECT_FALSE(datalayer.system.info.fire_alarm_active);
}
