#pragma once

// Low level driver for the bus of the Vista 20SE.
//
// Based on the driver of vista_alarm_panel (https://github.com/Dilbert66/esphome-components), which is for the newer
// panels. The message queue, the fault queue, the sending and the decoding of the device messages are the same.
// What is different on the 20SE bus:
//   - The panel sends the status flags at 2400 baud, in a message without a command byte that starts with the zone.
//   - The display text follows in 8 separate messages of 4 characters: FE and then 7 times FF.
//     In program mode it is a single FE message of 32 characters at 4800 baud.
//   - Keypads have no address. A key is sent three times at 2400 baud 5N1 in the sync pulse, without an acknowledgment.
//   - There is one zone expander, with address 1, for zones 10 to 17.

#if !defined(USE_ESP_IDF)
#include "Arduino.h"
#endif

#include <atomic>
#include "ECPSoftwareSerial.h"

#define OUTBUFSIZE 30
#define CMDBUFSIZE 50
#define KEYQUEUESIZE 50
#ifdef ESP32
#define CMDQUEUESIZE 8
#else
#define CMDQUEUESIZE 4
#endif
#define FAULTQUEUESIZE 5
#define STATUSCMDBYTES 5

// Zone expander (4219/4229)
#define EXPANDER_ADDR 1
#define EXPANDER_FIRST_ZONE 10
#define EXPANDER_LAST_ZONE 17

// Used to read bits of the status message
#define BIT_MASK_BYTE1_BEEP 0x07
#define BIT_MASK_BYTE1_NIGHT 0x10

#define BIT_MASK_BYTE2_ARMED_HOME 0x80
#define BIT_MASK_BYTE2_LOW_BAT 0x40
#define BIT_MASK_BYTE2_ZONE_FIRE 0x20
#define BIT_MASK_BYTE2_READY 0x10
#define BIT_MASK_BYTE2_AC_LOSS 0x08  // ???
#define BIT_MASK_BYTE2_SYSTEM_FLAG 0x04
#define BIT_MASK_BYTE2_CHECK_FLAG 0x02
#define BIT_MASK_BYTE2_FIRE 0x01

#define BIT_MASK_BYTE3_INSTANT 0x80
#define BIT_MASK_BYTE3_PROGRAM 0x40
#define BIT_MASK_BYTE3_CHIME_MODE 0x20
#define BIT_MASK_BYTE3_BYPASS 0x10
#define BIT_MASK_BYTE3_AC_POWER 0x08
#define BIT_MASK_BYTE3_ARMED_AWAY 0x04
#define BIT_MASK_BYTE3_ZONE_ALARM 0x02
#define BIT_MASK_BYTE3_IN_ALARM 0x01

// States of the rx interrupt
#define sSyncLow 1
#define sSyncHigh 2
#define sCmdLow 3
#define sCmdHigh 4
#define sSyncInit 6
#define sCmdData 7

struct statusFlagType
{
  char beeps : 3;
  uint8_t armedStay : 1;
  uint8_t armedAway : 1;
  uint8_t night : 1;
  uint8_t instant : 1;
  uint8_t chime : 1;
  uint8_t acPower : 1;
  uint8_t acLoss : 1;
  uint8_t ready : 1;
  uint8_t programMode : 1;
  uint8_t alarm : 1;
  uint8_t check : 1;
  uint8_t systemFlag : 1;
  uint8_t lowBattery : 1;
  uint8_t fire : 1;
  uint8_t fireZone : 1;
  uint8_t backlight : 1;
  uint8_t bypass : 1;
  uint8_t inAlarm : 1;
  uint8_t zone;
  char prompt1[18];
  char prompt2[18];
  struct
  {
    int code;
    uint8_t qual;
    uint8_t data;
    uint8_t partition;
  } lrr;
};

struct expanderType
{
  char expansionAddr;  // 0 = none
  char expFault;
  char expFaultBits;
  char relayState;
};

struct cmdQueueItem
{
  char cbuf[CMDBUFSIZE];
  char extbuf[CMDBUFSIZE];
  bool newCmd;
  bool newExtCmd;
  size_t size;
  size_t rawsize;
  struct statusFlagType statusFlags;
};

class Vista
{
 public:
  Vista();
  void begin(int receivePin, int transmitPin, int monitorTxPin, bool invertRx = true, bool invertTx = true,
             bool invertMon = true, uint8_t inputRx = INPUT, uint8_t inputMon = INPUT);
  void stop();
  bool handle();

  // Queues all of the keys, or none and returns false if they do not fit. Characters that are not keys are skipped.
  bool write(const char *keys);
  bool charAvail() { return _outbufIdx != _inbufIdx; }

  bool cmdAvail() { return _outcmdIdx != _incmdIdx; }
  cmdQueueItem *getNextCmd();

  void enableExpander() { _expander.expansionAddr = EXPANDER_ADDR; }
  // Returns false if the expander emulation is off, or if it has no such zone
  bool setExpFault(int zone, bool fault);

  // Called by the interrupts
  void rxHandleISR();
  void txHandleISR();

  // Totals since the start, so that the main loop can log what was lost
  uint32_t droppedMessages() { return _droppedMessages; }  // panel messages dropped because the queue was full

  bool lrrSupervisor = false;
  std::atomic<bool> connected{false};

 private:
  SoftwareSerial *vistaSerial = nullptr, *vistaSerialMonitor = nullptr;
  statusFlagType statusFlags = {};
  bool _newExtCmd = false, _newCmd = false;
  char *_cbuf, *_extbuf, *_extcmd;
  int _rxPin = -1, _monitorPin = -1;
  bool _invertRead = true;

  // Keys. Written by the main loop and read by the panel task.
  char *_outbuf;
  std::atomic<uint8_t> _outbufIdx{0}, _inbufIdx{0};

  // Messages. Written by the panel task and read by the main loop.
  cmdQueueItem *_cmdQueue;
  std::atomic<uint8_t> _outcmdIdx{0}, _incmdIdx{0};
  std::atomic<uint32_t> _droppedMessages{0};

  // Expander faults. Written by the main loop, and read by the panel task and the interrupt.
  expanderType _expander = {};
  expanderType *_faultQueue;  // each entry keeps the fault as it was when it happened
  std::atomic<uint8_t> _outFaultIdx{0}, _inFaultIdx{0};

  // Shared with the interrupts
  volatile uint8_t _rxState = sSyncInit;
  volatile unsigned long _lowTime = 0, _highTime = 0, _syncTime = 0;
  volatile bool _shortSync = false;
  volatile bool _is2400 = true;
  volatile bool _okToSend = false;
  volatile bool _sending = false;
  volatile uint8_t _markPulse = 0;

  int _extIdx = 0;
  bool _ownTx = false;  // _extbuf has what we sent
  char _expectByte = 0;
  char _tempPrompt[33] = {};
  uint8_t _promptIdx = 0;

  static bool isKey(char key);
  bool setNextFault(const expanderType &fault);
  expanderType getNextFault();

  void onStatus(char *);
  void onDisplay();
  void onLrr(char *);
  void onExp(char *);
  void writeChars();
  bool readChars(int, char *, int *, int limit = CMDBUFSIZE);
  void readPromptChars(int *);
  bool validChksum(char *, int, int);
  size_t decodePacket();
  size_t rejectPacket(char reason);
  bool getExtBytes();
  void pushExtBuffer();
  void pushOwnTx();
  void keepCmd(size_t size);
  void sendBuffer(char *lcbuf, uint8_t lcbuflen);
  void ckSumSendBuffer(char *lcbuf, uint8_t lcbuflen);
  void pushCmdQueueItem(size_t cmdsize = 0, size_t rawsize = 0);
  int toDec(int);

#if defined(ESP32)
  // The interrupts use this. Arduino's own micros() is in flash, so it can't run while the flash is being written.
  static unsigned long IRAM_ATTR micros() { return (unsigned long) (esp_timer_get_time()); }
#endif

#if defined(USE_ESP_IDF)
  static unsigned long millis() { return (unsigned long) (esp_timer_get_time() / 1000ULL); }
  static void delayMicroseconds(uint32_t us)
  {
    int64_t end = esp_timer_get_time() + us;
    while (esp_timer_get_time() < end)
      ;
  }
#endif
};
