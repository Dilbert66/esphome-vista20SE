#pragma once

// ESPHome component for the Honeywell/Ademco Vista 20SE alarm panel.
//
// Vista20SEPanel sits between the low level bus driver (class Vista, see vista.h) and ESPHome. It decodes the messages
// that the driver receives, tracks the state of the zones, publishes it to the configured sensors, and sends keys back
// to the panel. The id codes of the sensors and the actions are the same as those of vista_alarm_panel.

#include "esphome/core/component.h"
#include "esphome/core/defines.h"
#include "esphome/components/binary_sensor/binary_sensor.h"
#include "esphome/components/text_sensor/text_sensor.h"
#ifdef USE_API_CUSTOM_SERVICES
#include "esphome/components/api/custom_api_device.h"
#endif
#ifdef USE_MQTT
#include "esphome/components/mqtt/mqtt_client.h"
#endif

#include <string>
#include <vector>

#include "vista.h"

namespace esphome
{
namespace alarm_panel
{

// Keep these two in the same order as in __init__.py
enum Light : uint8_t
{
  LIGHT_AC,
  LIGHT_BATTERY,
  LIGHT_TROUBLE,
  LIGHT_BYPASS,
  LIGHT_READY,
  LIGHT_ARMED,
  LIGHT_ARMED_AWAY,
  LIGHT_ARMED_STAY,
  LIGHT_ARMED_INSTANT,
  LIGHT_ARMED_NIGHT,
  LIGHT_ALARM,
  LIGHT_FIRE,
  LIGHT_CHIME,
  LIGHT_COUNT,
};

enum Text : uint8_t
{
  TEXT_STATE,
  TEXT_LINE1,
  TEXT_LINE2,
  TEXT_BEEPS,
  TEXT_ZONES,
  TEXT_LRR,
  TEXT_RF,
  TEXT_COUNT,
};

class Vista20SEPanel : public PollingComponent
#ifdef USE_API_CUSTOM_SERVICES
    ,
                       public api::CustomAPIDevice
#endif
{
 public:
  Vista20SEPanel();

  // --- Configuration, called by the generated code with the values from the yaml ---

  void set_pins(int rx, int tx, int monitor)
  {
    rxPin_ = rx;
    txPin_ = tx;
    monitorPin_ = monitor;
  }
  void set_inverted(bool rx, bool tx, bool monitor)
  {
    invertRx_ = rx;
    invertTx_ = tx;
    invertMonitor_ = monitor;
  }
  void set_input_modes(uint8_t rx, uint8_t monitor)
  {
    inputRx_ = rx;
    inputMonitor_ = monitor;
  }
  void set_access_code(const char *code) { accessCode_ = code; }
  // Refuse to disarm without a code, instead of using the access code from the yaml
  void set_require_disarm_code(bool require) { requireDisarmCode_ = require; }
  void set_quick_arm(bool quickArm) { quickArm_ = quickArm; }
  void set_lrr_supervisor(bool enable) { vista_.lrrSupervisor = enable; }
  void set_expander() { vista_.enableExpander(); }
  // Time in ms before a zone or alarm status that the panel no longer reports is cleared
  void set_ttl(uint32_t ttl) { ttl_ = ttl; }
  // 0 = off, 1 = messages, 2 = also messages of other devices, 3 = also keys that we send (can show codes)
  void set_debug(uint8_t debug) { debug_ = debug; }
  void set_panel_texts(const char *fault, const char *bypass, const char *alarm, const char *hitstar)
  {
    faultText_ = fault;
    bypassText_ = bypass;
    alarmText_ = alarm;
    hitstarText_ = hitstar;
  }
  void add_rf_device(uint32_t serial, uint8_t loopMask, uint8_t zone)
  {
    rfDevices_.push_back({serial, loopMask, zone});
  }

  void set_light_sensor(uint8_t light, binary_sensor::BinarySensor *sensor) { lights_[light].sensor = sensor; }
  void add_relay_sensor(uint8_t addr, uint8_t channel, binary_sensor::BinarySensor *sensor)
  {
    relays_.push_back({addr, channel, sensor});
  }
  void set_zone_sensor(uint8_t zone, binary_sensor::BinarySensor *sensor) { zones_[zone].binarySensor = sensor; }
  void set_text_sensor(uint8_t text, text_sensor::TextSensor *sensor) { texts_[text].sensor = sensor; }
  void set_zone_text_sensor(uint8_t zone, text_sensor::TextSensor *sensor) { zones_[zone].textSensor = sensor; }
  // Only called when web_keypad is used, see get_id_type()
  void add_id_code(const EntityBase *sensor, const char *code) { idCodes_.push_back({sensor, code}); }
  const char *get_id_code(const EntityBase *sensor) const;

  // --- Lifecycle ---

  void setup() override;
  void update() override;
  void dump_config() override;
  void on_shutdown() override { stop(); }
  // Disconnects from the panel, until the next restart
  void stop();
  bool connected() const { return vista_.connected; }

  // --- Panel commands, also registered as Home Assistant actions. The only partition is 1. ---

  void alarm_disarm(std::string code, int32_t partition) { set_alarm_state("D", code, partition); }
  void alarm_arm_home(int32_t partition) { set_alarm_state("S", "", partition); }
  void alarm_arm_night(int32_t partition) { set_alarm_state("N", "", partition); }
  void alarm_arm_away(int32_t partition) { set_alarm_state("A", "", partition); }
  void alarm_keypress(std::string keys) { alarm_keypress_partition(keys, 1); }
  void alarm_keypress_partition(std::string keys, int32_t partition);
  void set_zone_fault(int32_t zone, bool fault);
  // S = arm stay, A or W = arm away, N = arm night, D = disarm
  void set_alarm_state(const std::string &state, std::string code = "", int32_t partition = 1);

 protected:
  static constexpr uint8_t MAX_ZONE = 99;  // the panel sends the zone as two digits

  struct LightOutput
  {
    binary_sensor::BinarySensor *sensor{nullptr};
    bool on{false};
  };
  struct TextOutput
  {
    text_sensor::TextSensor *sensor{nullptr};
    std::string text;
  };
  struct RelayOutput
  {
    uint8_t addr;
    uint8_t channel;
    binary_sensor::BinarySensor *sensor;
  };
  struct IdCode
  {
    const EntityBase *sensor;
    const char *code;
  };
  struct RfDevice
  {
    uint32_t serial;
    uint8_t loopMask;  // bit of the RF status byte that signals an open zone
    uint8_t zone;
  };
  struct Zone
  {
    binary_sensor::BinarySensor *binarySensor{nullptr};
    text_sensor::TextSensor *textSensor{nullptr};
    uint32_t time{0};  // when the panel last reported this zone
    bool open{false};
    bool bypass{false};
    bool alarm{false};
    bool lowBattery{false};
    bool external{false};  // opened by an RF or expander message, which will also send the close
  };

  void servicePanel_();
  void logLostData_();
  void logMessage_(const cmdQueueItem &msg);
  bool isPartitionValid_(int32_t partition);
  bool sendKeys_(const std::string &keys);

  void processExpanderMessage_(const char *cbuf);
  void processRfMessage_(const char *cbuf);
  void processLrrMessage_(const statusFlagType &flags);
  void processDisplayMessage_(const statusFlagType &flags);
  void processZonePrompt_(const statusFlagType &flags);
  void refreshZones_();

  void publishLight_(Light light, bool on);
  void publishText_(Text text, const std::string &value, bool onlyChanges = true);
  void publishZone_(uint8_t zone);

#ifdef USE_MQTT
  void onMqttMessage_(JsonObject payload);
#endif
#ifdef USE_ESP32
  static void panelTask_(void *args);
  TaskHandle_t task_{nullptr};
#endif

  Vista vista_;

  int rxPin_{-1}, txPin_{-1}, monitorPin_{-1};
  bool invertRx_{true}, invertTx_{true}, invertMonitor_{true};
  uint8_t inputRx_{INPUT}, inputMonitor_{INPUT};
  const char *accessCode_{""};
  const char *faultText_{""}, *bypassText_{""}, *alarmText_{""}, *hitstarText_{""};
  bool requireDisarmCode_{true};
  bool quickArm_{false};
  uint8_t debug_{0};
  uint32_t ttl_{30000};

  LightOutput lights_[LIGHT_COUNT];
  TextOutput texts_[TEXT_COUNT];
  Zone zones_[MAX_ZONE + 1];
  std::vector<RelayOutput> relays_;
  std::vector<RfDevice> rfDevices_;
  std::vector<IdCode> idCodes_;

  uint32_t alarmTime_{0}, batteryTime_{0};  // when the panel last reported these
  bool alarm_{false}, battery_{false};
  uint32_t lastDataTime_{0};
  uint32_t lostDataLogTime_{0}, loggedMessages_{0}, loggedParityErrors_{0};
};

// For web_keypad, which uses the same names for all panel components
extern Vista20SEPanel *alarmPanelPtr;
// The id code of the given sensor, or "" if it is not one of ours or there is no panel yet
const char *get_id_type(const EntityBase *entity);

}  // namespace alarm_panel
}  // namespace esphome
