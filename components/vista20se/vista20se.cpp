#include "vista20se.h"
#include "contact_id.h"

#include "esphome/core/hal.h"
#include "esphome/core/log.h"
#include "esphome/core/progmem.h"

#include <cinttypes>
#include <cstring>

#ifdef USE_ESP32
#include <esp_chip_info.h>
#endif

namespace esphome
{
namespace alarm_panel
{

static const char *const TAG = "vista20se";

// First byte of the messages that we handle
static constexpr uint8_t MSG_DISPLAY = 0xFE;
static constexpr uint8_t MSG_LRR = 0xF9;       // long range radio (event report)
static constexpr uint8_t MSG_EXPANDER = 0xFA;  // zone expander or relay module
static constexpr uint8_t MSG_RF = 0xFB;        // RF receiver

static constexpr uint32_t DATA_TIMEOUT = 15000;            // ms without any data from the panel
static constexpr uint32_t LOST_DATA_LOG_INTERVAL = 10000;  // ms, at most one warning in this time
static constexpr uint32_t MESSAGE_TIMEOUT = 30000;         // ms before the LRR and RF texts are cleared

// The states that the alarm panel of Home Assistant uses. It likes to see "unavailable" instead of not ready.
static const char *const STATE_ARMED_AWAY = "armed_away";
static const char *const STATE_ARMED_STAY = "armed_home";
static const char *const STATE_ARMED_NIGHT = "armed_night";
static const char *const STATE_DISARMED = "disarmed";
static const char *const STATE_TRIGGERED = "triggered";
static const char *const STATE_NOT_READY = "unavailable";

// ===================================================================================================
// Setup and shutdown
// ===================================================================================================

Vista20SEPanel *alarmPanelPtr = nullptr;

const char *get_id_type(const EntityBase *entity)
{
  return alarmPanelPtr != nullptr ? alarmPanelPtr->get_id_code(entity) : "";
}

Vista20SEPanel::Vista20SEPanel() { alarmPanelPtr = this; }

const char *Vista20SEPanel::get_id_code(const EntityBase *sensor) const
{
  for (const auto &id : idCodes_)
  {
    if (id.sensor == sensor)
      return id.code;
  }
  return "";
}

void Vista20SEPanel::setup()
{
#ifdef USE_API_CUSTOM_SERVICES
  register_service(&Vista20SEPanel::alarm_keypress, "alarm_keypress", {"keys"});
  register_service(&Vista20SEPanel::alarm_keypress_partition, "alarm_keypress_partition", {"keys", "partition"});
  register_service(&Vista20SEPanel::alarm_disarm, "alarm_disarm", {"code", "partition"});
  register_service(&Vista20SEPanel::alarm_arm_home, "alarm_arm_home", {"partition"});
  register_service(&Vista20SEPanel::alarm_arm_night, "alarm_arm_night", {"partition"});
  register_service(&Vista20SEPanel::alarm_arm_away, "alarm_arm_away", {"partition"});
  register_service(&Vista20SEPanel::set_zone_fault, "set_zone_fault", {"zone", "fault"});
#endif

#ifdef USE_MQTT
  mqtt::global_mqtt_client->subscribe_json(mqtt::global_mqtt_client->get_topic_prefix() + "/alarm/set",
                                           [this](const std::string &topic, JsonObject payload)
                                           { onMqttMessage_(payload); });
#endif

  // Initial states, until the panel sends the real ones
  lights_[LIGHT_AC].on = true;
  for (auto &light : lights_)
  {
    if (light.sensor != nullptr)
      light.sensor->publish_state(light.on);
  }
  for (auto &relay : relays_)
    relay.sensor->publish_state(false);
  for (uint8_t zone = 1; zone <= MAX_ZONE; zone++)
    publishZone_(zone);
  publishText_(TEXT_STATE, STATE_NOT_READY, false);
  publishText_(TEXT_BEEPS, "0", false);
  publishText_(TEXT_ZONES, "", false);
  publishText_(TEXT_LRR, "", false);
  publishText_(TEXT_RF, "", false);

  lastDataTime_ = millis();
#ifdef USE_ESP32
  // The panel gets its own task, on the second core if there is one. This keeps its interrupts off the
  // core that runs the network code.
  esp_chip_info_t info;
  esp_chip_info(&info);
  xTaskCreatePinnedToCore(panelTask_, "vista20se", 4096, this, 10, &task_, info.cores > 1 ? 1 : 0);
  if (task_ == nullptr)
    mark_failed();
#else
  vista_.begin(rxPin_, txPin_, monitorPin_, invertRx_, invertTx_, invertMonitor_, inputRx_, inputMonitor_);
#endif
}

void Vista20SEPanel::stop()
{
#ifdef USE_ESP32
  if (task_ != nullptr)
    vTaskSuspend(task_);
#endif
  vista_.stop();
  stop_poller();
}

void Vista20SEPanel::dump_config()
{
  ESP_LOGCONFIG(TAG,
                "Vista 20SE:\n"
                "  Pins: rx GPIO%d, tx GPIO%d, monitor %d\n"
                "  Quick arm: %s\n"
                "  RF devices: %u\n"
                "  LRR supervisor: %s",
                rxPin_, txPin_, monitorPin_, YESNO(quickArm_), (unsigned) rfDevices_.size(),
                YESNO(vista_.lrrSupervisor));
}

// ===================================================================================================
// Main loop
//
// Data from the panel must be handled quickly, or we miss the window to respond. On the ESP32 a separate
// task does this. The ESP8266 does it from the main loop (servicePanel_).
// In both cases the driver queues complete messages, and update() processes them.
// ===================================================================================================

#ifdef USE_ESP32

void Vista20SEPanel::panelTask_(void *args)
{
  auto *panel = static_cast<Vista20SEPanel *>(args);
  Vista &vista = panel->vista_;

  // Start the driver from this task, so that its interrupts run on the task's core
  vista.begin(panel->rxPin_, panel->txPin_, panel->monitorPin_, panel->invertRx_, panel->invertTx_,
              panel->invertMonitor_, panel->inputRx_, panel->inputMonitor_);

  uint32_t dataTime = millis();
  for (;;)
  {
    if (vista.handle())
    {
      dataTime = millis();
      vista.connected = true;
      continue;
    }
    // A key must be sent within 5 ms after the start of the sync pulse, so don't wait longer than this
    vTaskDelay(pdMS_TO_TICKS(2));
    if (millis() - dataTime > DATA_TIMEOUT)
      vista.connected = false;
  }
}

void Vista20SEPanel::servicePanel_() {}

#else

void Vista20SEPanel::servicePanel_()
{
  // If there are keys to be sent, stay here for a few ms so that we don't miss the start of the sync pulse
  static uint32_t dataTime = millis();
  const uint32_t start = millis();
  do
  {
    if (vista_.handle())
    {
      dataTime = millis();
      vista_.connected = true;
      break;
    }
  } while (vista_.connected && vista_.charAvail() && millis() - start <= 5);

  if (millis() - dataTime > DATA_TIMEOUT)
    vista_.connected = false;
}

#endif

void Vista20SEPanel::update()
{
  servicePanel_();

  const uint32_t now = millis();
  if (vista_.connected)
    lastDataTime_ = now;
  else if (now - lastDataTime_ > DATA_TIMEOUT)
  {
    lastDataTime_ = now;
    ESP_LOGE(TAG, "Data timeout. Is the panel connected?");
  }
  logLostData_();

  const cmdQueueItem *msg = vista_.getNextCmd();
  if (msg == nullptr)
    return;

  logMessage_(*msg);
  const char *cbuf = msg->cbuf;
  if (msg->newExtCmd)
  {
    // Byte 12 is set if the message could not be decoded
    if (cbuf[0] == MSG_EXPANDER && !cbuf[12])
      processExpanderMessage_(cbuf);
    else if (cbuf[0] == MSG_RF && !cbuf[12] && cbuf[1] == 4)
      processRfMessage_(cbuf);
  }
  else if (msg->newCmd)
  {
    if (cbuf[0] == MSG_DISPLAY)
      processDisplayMessage_(msg->statusFlags);
    else if (cbuf[0] == MSG_LRR && cbuf[3] == 0x58)  // messages of this type are the event reports
      processLrrMessage_(msg->statusFlags);
  }
  refreshZones_();
}

// ===================================================================================================
// Commands to the panel
// ===================================================================================================

bool Vista20SEPanel::isPartitionValid_(int32_t partition)
{
  if (partition == 0 || partition == 1)
    return true;
  ESP_LOGW(TAG, "Command ignored: there is no partition %" PRId32, partition);
  return false;
}

// Queues all of the keys, or none if they do not fit
bool Vista20SEPanel::sendKeys_(const std::string &keys)
{
  // The keys can contain the access code, so only show them at the highest debug level
  if (debug_ > 2)
    ESP_LOGD(TAG, "Sending keys: %s", keys.c_str());
  if (vista_.write(keys.c_str()))
    return true;
  ESP_LOGW(TAG, "Keys not sent: they do not fit in the key queue");
  return false;
}

// Sends keys to the panel. A single letter S, A, W or N is a command and not a key.
void Vista20SEPanel::alarm_keypress_partition(std::string keys, int32_t partition)
{
  if (!isPartitionValid_(partition))
    return;
  if (keys.length() == 1 && strchr("SAWN", keys[0]) != nullptr)
  {
    set_alarm_state(keys, "", partition);
    return;
  }
  if (keys.find_first_not_of("0123456789*# ") != std::string::npos)
  {
    ESP_LOGW(TAG, "Keys not sent: only 0 to 9, * and # are supported");
    return;
  }
  sendKeys_(keys);
}

void Vista20SEPanel::set_alarm_state(const std::string &state, std::string code, int32_t partition)
{
  if (!isPartitionValid_(partition))
    return;

  const char *keys;
  if (state == "S")
    keys = "3";
  else if (state == "A" || state == "W")
    keys = "2";
  else if (state == "N")
    keys = "33";
  else if (state == "D")
    keys = "1";
  else
  {
    ESP_LOGW(TAG, "Unknown command ignored");
    return;
  }

  const bool isDisarm = state == "D";
  if (!isDisarm)
  {
    if (lights_[LIGHT_ARMED].on)
    {
      ESP_LOGD(TAG, "Arm command ignored: already armed");
      return;
    }
    if (quickArm_)
    {
      sendKeys_(std::string("#") + keys);
      return;
    }
  }

  // Use the configured access code if we did not get a code. A wrong code is not replaced, so it is refused.
  if (code.empty())
  {
    if (isDisarm && requireDisarmCode_)
    {
      ESP_LOGW(TAG, "Disarm refused: no code was given and require_disarm_code is on");
      return;
    }
    code = accessCode_;
  }
  if (code.length() != 4 || code.find_first_not_of("0123456789") != std::string::npos)
  {
    ESP_LOGW(TAG, "Command ignored: it needs a 4 digit access code");
    return;
  }

  // The disarm sequence is sent twice
  if (sendKeys_(code + keys) && isDisarm)
    sendKeys_(code + keys);
}

// Opens or closes a zone of the zone expander that we emulate
void Vista20SEPanel::set_zone_fault(int32_t zone, bool fault)
{
  if (!vista_.setExpFault(zone, fault))
    ESP_LOGW(TAG, "Zone fault ignored: this needs expanderaddr1, and a zone from %d to %d", EXPANDER_FIRST_ZONE,
             EXPANDER_LAST_ZONE);
}

#ifdef USE_MQTT
// Handles a command received on the <prefix>/alarm/set topic. Supported messages:
//   {"state": "<letter>", "code": "1234"}  see set_alarm_state()
//   {"keys": "<keys>"}                     see alarm_keypress_partition()
//   {"zone": 10, "fault": true}            see set_zone_fault(). Fault can also be "ON" or "OFF"
void Vista20SEPanel::onMqttMessage_(JsonObject payload)
{
  const int partition = payload["partition"] | 1;
  if (payload["state"].is<const char *>())
  {
    std::string code;
    if (!payload["code"].isNull())
      code = payload["code"].as<std::string>();  // also converts a number, so that a wrong one is refused
    set_alarm_state(payload["state"].as<std::string>(), code, partition);
  }
  else if (payload["keys"].is<const char *>())
    alarm_keypress_partition(payload["keys"].as<std::string>(), partition);
  else if (!payload["zone"].isNull() && !payload["fault"].isNull())
  {
    const std::string fault = payload["fault"].as<std::string>();  // a json true converts to "true"
    set_zone_fault(payload["zone"].as<int>(), fault == "true" || fault == "ON" || fault == "on" || fault == "1");
  }
}
#endif

// ===================================================================================================
// Device messages (zone expander, relays and RF)
// ===================================================================================================

// Format: [0xFA] [deviceid] [subcommand] [channel/zone] [on/off] [relaydata]
void Vista20SEPanel::processExpanderMessage_(const char *cbuf)
{
  const uint8_t device = cbuf[1];
  const uint8_t subcommand = cbuf[2];
  const uint8_t channel = cbuf[3];
  const uint8_t value = cbuf[4];

  auto setZone = [this](uint8_t number, bool open)
  {
    Zone &zone = zones_[number];
    const bool changed = zone.open != open;
    zone.time = millis();
    zone.open = open;
    zone.external = open;
    if (changed)
      publishZone_(number);
  };

  if (subcommand == 0xF1 && channel > 0 && channel <= MAX_ZONE)
  {
    // Status of a single zone
    setZone(channel, value);
  }
  else if (subcommand == 0xF7 && device == EXPANDER_ADDR)
  {
    // Status of all 8 zones of the expander, sent every 30 seconds. The high bit is the first zone.
    for (uint8_t x = 0; x < 8; x++)
      setZone(EXPANDER_FIRST_ZONE + x, value & (0x80 >> x));
  }
  else if (subcommand == 0x00 && channel > 0)
  {
    // Relay on or off, channel 1 to 4
    ESP_LOGD(TAG, "Relay address %d channel %d: %s", device, channel, ONOFF(value));
    for (auto &relay : relays_)
    {
      if (relay.addr == device && relay.channel == channel)
        relay.sensor->publish_state(value);
    }
  }
  else if (subcommand == 0x0D && channel > 0)
  {
    ESP_LOGD(TAG, "Relay address %d channel %d: %s, 1 second pulses", device, channel, ONOFF(value));
  }
}

// Format: [0xFB] [0x04] [3 byte serial number] [status]
// Status bits, from the low bit up:
//   1 - ? (loop flag?), 2 - Low battery, 3 - Supervision, 4 - ?, 5 - Loop 3, 6 - Loop 2, 7 - Loop 4, 8 - Loop 1
void Vista20SEPanel::processRfMessage_(const char *cbuf)
{
  const uint32_t serial = ((uint32_t) cbuf[2] << 16) | ((uint32_t) cbuf[3] << 8) | (uint32_t) cbuf[4];
  const uint8_t status = cbuf[5];

  char text[16];
  snprintf(text, sizeof(text), "%07" PRIu32 ",%02x", serial, status);
  ESP_LOGI(TAG, "RF device: %s", text);
  publishText_(TEXT_RF, text, false);
  set_timeout("rf", MESSAGE_TIMEOUT, [this]() { publishText_(TEXT_RF, ""); });

  // Supervision messages don't have the state of the zone
  if (status & 0x05)
    return;
  for (const auto &rf : rfDevices_)
  {
    if (rf.serial != serial)
      continue;
    Zone &zone = zones_[rf.zone];
    zone.time = millis();
    zone.open = status & rf.loopMask;
    zone.external = zone.open;
    zone.lowBattery = status & 0x02;
    publishZone_(rf.zone);
  }
}

// ===================================================================================================
// Display messages
//
// This is what a keypad shows: two lines of text, the beeps and the status lights. If the message is about a zone, the
// text tells what is up with it, e.g. "FAULT 05". The panel cycles through these zones, one per message. It does not
// tell when a zone closes, so we close zones that it stopped reporting (see refreshZones_).
// ===================================================================================================

void Vista20SEPanel::processDisplayMessage_(const statusFlagType &flags)
{
  const uint32_t now = millis();

  if (debug_ > 0)
    ESP_LOGI(TAG, "Prompt: %s | %s | Beeps: %d", flags.prompt1, flags.prompt2, flags.beeps);
  publishText_(TEXT_LINE1, flags.prompt1);
  publishText_(TEXT_LINE2, flags.prompt2);
  publishText_(TEXT_BEEPS, std::to_string((int) flags.beeps));

  // Answer "Press * to show faults", so that the panel starts to show the zones. Don't do this in between other keys.
  if ((strstr(flags.prompt1, hitstarText_) != nullptr || strstr(flags.prompt2, hitstarText_) != nullptr) &&
      !vista_.charAvail())
    vista_.write("*");

  if (!flags.systemFlag)
    processZonePrompt_(flags);

  if (flags.inAlarm)
  {
    alarm_ = true;
    alarmTime_ = now;
  }
  else if (alarm_ && now - alarmTime_ > ttl_)
    alarm_ = false;

  if (flags.lowBattery)
  {
    battery_ = true;
    batteryTime_ = now;
  }
  else if (battery_ && now - batteryTime_ > ttl_)
    battery_ = false;

  publishLight_(LIGHT_FIRE, flags.fire);
  publishLight_(LIGHT_ALARM, alarm_);
  publishLight_(LIGHT_CHIME, flags.chime);
  publishLight_(LIGHT_AC, flags.acPower);
  publishLight_(LIGHT_BATTERY, battery_);
  publishLight_(LIGHT_BYPASS, flags.bypass);
  publishLight_(LIGHT_READY, flags.ready);

  // Messages about a zone don't have these
  const bool isArmed = flags.armedAway || flags.armedStay;
  const bool isNight = isArmed && flags.night;
  if (flags.systemFlag)
  {
    publishLight_(LIGHT_ARMED, isArmed);
    publishLight_(LIGHT_ARMED_AWAY, flags.armedAway && !isNight);
    publishLight_(LIGHT_ARMED_STAY, isNight || (flags.armedStay && !flags.armedAway));
    publishLight_(LIGHT_ARMED_NIGHT, isNight);
    publishLight_(LIGHT_ARMED_INSTANT, flags.instant);
    publishLight_(LIGHT_TROUBLE, !flags.acPower || battery_);
  }

  const char *state = nullptr;
  if (flags.fire || flags.inAlarm)
    state = STATE_TRIGGERED;
  else if (flags.ready)
    state = STATE_DISARMED;
  else if (flags.systemFlag)
  {
    if (isNight)
      state = STATE_ARMED_NIGHT;
    else if (flags.armedAway)
      state = STATE_ARMED_AWAY;
    else if (flags.armedStay)
      state = STATE_ARMED_STAY;
    else
      state = STATE_NOT_READY;
  }
  if (state != nullptr)
    publishText_(TEXT_STATE, state);
}

// Updates the zone that the display shows
void Vista20SEPanel::processZonePrompt_(const statusFlagType &flags)
{
  // The text must be the complete first word
  auto startsWith = [&flags](const char *word)
  {
    const size_t len = strlen(word);
    return len > 0 && len < 16 && strncmp(flags.prompt1, word, len) == 0 && flags.prompt1[len] == ' ';
  };
  const bool isFault = startsWith(faultText_);
  const bool isBypass = startsWith(bypassText_);
  const bool isAlarm = startsWith(alarmText_);
  if (!isFault && !isBypass && !isAlarm)
    return;

  if (isAlarm)
  {
    alarm_ = true;
    alarmTime_ = millis();
  }
  if (flags.zone < 1 || flags.zone > MAX_ZONE)
    return;

  Zone &zone = zones_[flags.zone];
  bool changed = false;
  auto set = [&changed](bool &value)
  {
    changed |= !value;
    value = true;
  };
  if (isFault)
  {
    set(zone.open);
    zone.external = false;
  }
  if (isBypass)
    set(zone.bypass);
  if (isAlarm)
    set(zone.alarm);
  zone.time = millis();
  if (changed)
    publishZone_(flags.zone);
}

// Clears zone states that no longer apply, and publishes the list of all zones that are not normal, e.g. "OP:5,BY:7".
//   OP = open, AL = alarm, BY = bypassed, LB = low battery
void Vista20SEPanel::refreshZones_()
{
  const uint32_t now = millis();
  std::string list;
  auto add = [&list](const char *code, uint8_t zone)
  {
    if (!list.empty())
      list += ',';
    list.append(code).append(std::to_string(zone));
  };

  for (uint8_t number = 1; number <= MAX_ZONE; number++)
  {
    Zone &zone = zones_[number];
    bool changed = false;
    auto clear = [&changed](bool &value)
    {
      changed |= value;
      value = false;
    };
    // No zone can be bypassed or in alarm if the light is off
    if (!lights_[LIGHT_BYPASS].on)
      clear(zone.bypass);
    if (!alarm_)
      clear(zone.alarm);
    // An external zone sends its own close
    if (zone.open && !zone.bypass && !zone.external && now - zone.time > ttl_)
      clear(zone.open);
    if (changed)
      publishZone_(number);

    if (zone.open)
      add("OP:", number);
    if (zone.alarm)
      add("AL:", number);
    if (zone.bypass)
      add("BY:", number);
    if (zone.lowBattery)
      add("LB:", number);
  }
  publishText_(TEXT_ZONES, list);
}

// ===================================================================================================
// Long range radio (LRR) messages: the event reports for the monitoring station
// ===================================================================================================

void Vista20SEPanel::processLrrMessage_(const statusFlagType &flags)
{
  const auto &lrr = flags.lrr;
  if (!lrr.code)
    return;

  // What the qualifier means depends on the type of event
  const char *qualifier = "";
  if (lrr.code < 400)
    qualifier = lrr.qual == 3 ? " Cleared" : "";
  else if (lrr.code == 570)
    qualifier = lrr.qual == 1 ? " Active" : " Cleared";
  else
    qualifier = lrr.qual == 1 ? " Restored" : "";

  char description[64];
  ESPHOME_strncpy_P(description, (ESPHOME_PGM_P) contactIdText(lrr.code), sizeof(description) - 1);
  description[sizeof(description) - 1] = 0;

  char text[96];
  snprintf(text, sizeof(text), "%d: %s %s %d%s", lrr.code, description + 1, description[0] == 'Z' ? "zone" : "user",
           lrr.data, qualifier);
  ESP_LOGI(TAG, "LRR: %s", text);
  publishText_(TEXT_LRR, text, false);
  set_timeout("lrr", MESSAGE_TIMEOUT, [this]() { publishText_(TEXT_LRR, ""); });
}

// ===================================================================================================
// Publishing and logging
// ===================================================================================================

void Vista20SEPanel::publishLight_(Light light, bool on)
{
  LightOutput &output = lights_[light];
  if (output.on == on)
    return;
  output.on = on;
  if (output.sensor != nullptr)
    output.sensor->publish_state(on);
}

void Vista20SEPanel::publishText_(Text text, const std::string &value, bool onlyChanges)
{
  TextOutput &output = texts_[text];
  if (output.sensor == nullptr || (onlyChanges && output.text == value))
    return;
  output.text = value;
  output.sensor->publish_state(value);
}

// Binary sensors are on when the zone is open.
// Text sensors get [B|A](O|C)[L]: Bypassed or Alarm, then Open or Closed, then Low battery.
void Vista20SEPanel::publishZone_(uint8_t number)
{
  const Zone &zone = zones_[number];
  if (zone.binarySensor != nullptr)
    zone.binarySensor->publish_state(zone.open);
  if (zone.textSensor != nullptr)
  {
    std::string text = zone.bypass ? "B" : zone.alarm ? "A" : "";
    text += zone.open ? "O" : "C";
    if (zone.lowBattery)
      text += "L";
    zone.textSensor->publish_state(text);
  }
}

// CMD = panel message, EXT = device message
void Vista20SEPanel::logMessage_(const cmdQueueItem &msg)
{
  if (debug_ < (msg.newExtCmd ? 2 : 1))
    return;
  char text[3 * CMDBUFSIZE + 1] = "";
  const size_t size = msg.size < CMDBUFSIZE ? msg.size : CMDBUFSIZE;
  for (size_t i = 0; i < size; i++)
    snprintf(text + 3 * i, 4, "%02X ", (uint8_t) msg.cbuf[i]);
  const bool isError = !msg.newExtCmd && !msg.newCmd && (uint8_t) msg.cbuf[0] >= 0xF0;
  ESP_LOGI(TAG, "%s: %s%s", msg.newExtCmd ? "EXT" : "CMD", text, isError ? "(checksum error)" : "");
}

void Vista20SEPanel::logLostData_()
{
  const uint32_t now = millis();
  if (now - lostDataLogTime_ < LOST_DATA_LOG_INTERVAL)
    return;
  lostDataLogTime_ = now;

  const uint32_t messages = vista_.droppedMessages();
  const uint32_t parityErrors = SoftwareSerial::parityErrors;
  if (messages != loggedMessages_)
    ESP_LOGW(TAG, "%" PRIu32 " panel messages lost, the main loop was too slow", messages - loggedMessages_);
  if (parityErrors != loggedParityErrors_)
    ESP_LOGD(TAG, "%" PRIu32 " bytes received with a parity error", parityErrors - loggedParityErrors_);
  loggedMessages_ = messages;
  loggedParityErrors_ = parityErrors;
}

}  // namespace alarm_panel
}  // namespace esphome
