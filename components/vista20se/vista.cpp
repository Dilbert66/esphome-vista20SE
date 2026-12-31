#include "vista.h"

#include <cstdlib>
#include <cstring>

#include "esphome/core/log.h"

static const char *const TAG = "vista20se";

static void IRAM_ATTR rxISRHandler(void *args)
{
  reinterpret_cast<Vista *>(args)->rxHandleISR();
}
static void IRAM_ATTR txISRHandler(void *args)
{
  reinterpret_cast<Vista *>(args)->txHandleISR();
}

static void startInterrupt(int pin, void (*handler)(void *), Vista *vista)
{
#if defined(ESP32)
  gpio_set_intr_type((gpio_num_t) pin, GPIO_INTR_ANYEDGE);
  gpio_isr_handler_add((gpio_num_t) pin, handler, vista);
#else
  attachInterruptArg(digitalPinToInterrupt(pin), handler, vista, CHANGE);
#endif
}

static void stopInterrupt(int pin)
{
#if defined(ESP32)
  gpio_intr_disable((gpio_num_t) pin);
  gpio_isr_handler_remove((gpio_num_t) pin);
#else
  detachInterrupt(digitalPinToInterrupt(pin));
#endif
}

// ===================================================================================================
// Setup and shutdown
// ===================================================================================================

Vista::Vista()
{
  _extbuf = new char[OUTBUFSIZE]();
  _extcmd = new char[OUTBUFSIZE]();
  _cbuf = new char[CMDBUFSIZE]();
  _outbuf = new char[KEYQUEUESIZE]();
  _cmdQueue = new cmdQueueItem[CMDQUEUESIZE]();
  _faultQueue = new expanderType[FAULTQUEUESIZE]();
}

void Vista::begin(int receivePin, int transmitPin, int monitorTxPin, bool invertRx, bool invertTx, bool invertMon,
                  uint8_t inputRx, uint8_t inputMon)
{
  _rxPin = receivePin;
  _monitorPin = monitorTxPin;
  _invertRead = invertRx;

#if defined(ESP32)
  // Fails if another component has already installed it. The interrupts then work, but not during flash writes.
  gpio_install_isr_service(VISTA_INTR_FLAGS);
#endif

  // panel data rx interrupt - yellow line
  vistaSerial = new SoftwareSerial(_rxPin, transmitPin, invertRx, invertTx, 2, 60 * 10, inputRx);
  vistaSerial->begin(2400, SWSERIAL_8E2);
  vistaSerial->processSingle = true;
  startInterrupt(_rxPin, rxISRHandler, this);

  // interrupt for capturing keypad/module data on green transmit line. -1 turns it off
  if (_monitorPin >= 0)
  {
    vistaSerialMonitor = new SoftwareSerial(_monitorPin, -1, invertMon, false, 2, 60 * 10, inputMon);
    vistaSerialMonitor->begin(4800, SWSERIAL_8E2);
    vistaSerialMonitor->processSingle = true;
    startInterrupt(_monitorPin, txISRHandler, this);
  }
}

void Vista::stop()
{
  if (vistaSerial != nullptr)
    stopInterrupt(_rxPin);
  if (vistaSerialMonitor != nullptr)
    stopInterrupt(_monitorPin);
  connected = false;
}

// ===================================================================================================
// Queues
// ===================================================================================================

expanderType Vista::getNextFault()
{
  expanderType fault = {};
  if (_inFaultIdx != _outFaultIdx)
  {
    fault = _faultQueue[_outFaultIdx];
    _outFaultIdx = (_outFaultIdx + 1) % FAULTQUEUESIZE;
  }
  return fault;
}

bool Vista::setNextFault(const expanderType &fault)
{
  uint8_t next = (_inFaultIdx + 1) % FAULTQUEUESIZE;
  if (next == _outFaultIdx)
    return false;  // full. The panel still gets the zone states from its regular poll
  _faultQueue[_inFaultIdx] = fault;
  _inFaultIdx = next;
  return true;
}

cmdQueueItem *Vista::getNextCmd()
{
  if (!cmdAvail())
    return nullptr;
  cmdQueueItem *c = &_cmdQueue[_outcmdIdx];
  _outcmdIdx = (_outcmdIdx + 1) % CMDQUEUESIZE;
  return c;
}

void Vista::pushCmdQueueItem(size_t size, size_t rawsize)
{
  uint8_t next = (_incmdIdx + 1) % CMDQUEUESIZE;
  if (next == _outcmdIdx)
  {
    // full: drop this message and keep the waiting ones, and the one that is being processed
    _droppedMessages = _droppedMessages + 1;
    return;
  }
  cmdQueueItem &q = _cmdQueue[_incmdIdx];
  q = {};  // cleared, so that short messages have no leftover bytes
  q.statusFlags = statusFlags;
  q.newCmd = _newCmd;
  q.newExtCmd = _newExtCmd;
  q.size = size;
  q.rawsize = rawsize;
  memcpy(q.cbuf, _newExtCmd ? _extcmd : _cbuf, size);
  if (_newExtCmd)
    memcpy(q.extbuf, _extbuf, rawsize);
  _incmdIdx = next;
}

// The function keys A to D are not supported, as their codes on this bus are not known
bool Vista::isKey(char key)
{
  return (key >= '0' && key <= '9') || key == '#' || key == '*';
}

bool Vista::write(const char *keys)
{
  size_t count = 0;
  for (const char *k = keys; *k; k++)
    count += isKey(*k);
  const size_t used = (_inbufIdx + KEYQUEUESIZE - _outbufIdx) % KEYQUEUESIZE;
  if (count > KEYQUEUESIZE - 1 - used)
    return false;

  uint8_t idx = _inbufIdx;
  for (const char *k = keys; *k; k++)
  {
    if (!isKey(*k))
      continue;
    _outbuf[idx] = *k;
    idx = (idx + 1) % KEYQUEUESIZE;
  }
  _inbufIdx = idx;  // the panel task only sees the keys when all of them are stored
  return true;
}

// ===================================================================================================
// Sending
// ===================================================================================================

// Sends one key. handle() calls this at the start of the sync pulse. The key itself goes out 4 ms after the start.
void Vista::writeChars()
{
  char c = _outbuf[_outbufIdx];
  _outbufIdx = (_outbufIdx + 1) % KEYQUEUESIZE;

  if (c == '#')
    c = 0x0B;
  else if (c == '*')
    c = 0x0A;
  else
    c -= '0';

  int t = 4000 - (int) (micros() - _lowTime);
  if (t > 0)
    delayMicroseconds(t);

  vistaSerial->setConfig(2400, SWSERIAL_5N1);
  vistaSerial->write(c);
  vistaSerial->write(c);
  vistaSerial->write(c);
  vistaSerial->setConfig(2400, SWSERIAL_8E2);
  _okToSend = false;
}

void Vista::ckSumSendBuffer(char *lcbuf, uint8_t lcbuflen)
{
  uint32_t chksum = 0;
  for (uint8_t x = 0; x < lcbuflen; x++)
    chksum += lcbuf[x];
  lcbuf[lcbuflen] = (char) ((chksum - 1) ^ 0xFF);
  sendBuffer(lcbuf, lcbuflen + 1);
}

// We can't receive what we send on the monitor pin, as the interrupts are off while a byte is sent. So copy it to the
// receive buffer, for pushOwnTx().
void Vista::sendBuffer(char *lcbuf, uint8_t lcbuflen)
{
  _sending = true;
  delayMicroseconds(500);
  for (uint8_t x = 0; x < lcbuflen; x++)
    vistaSerial->write(lcbuf[x]);
  memset(_extbuf, 0, OUTBUFSIZE);
  memcpy(_extbuf, lcbuf, lcbuflen);
  _extIdx = lcbuflen;
  _ownTx = true;
  _sending = false;
}

// ===================================================================================================
// Receiving
// ===================================================================================================

// Waits without giving up the processor, because the panel expects the answer right after the last byte.
// Returns false if there are more characters than the limit.
bool Vista::readChars(int ct, char buf[], int *idx, int limit)
{
  if (ct > limit || *idx + ct > CMDBUFSIZE)
    return false;
  int x = 0;
  unsigned long timeout = millis();
  while (x < ct && millis() - timeout < 100)
  {
    if (vistaSerial->available())
    {
      timeout = millis();
      buf[(*idx)++] = vistaSerial->read();
      x++;
    }
  }
  return true;
}

// The panel sends the zone number as two decimal digits
int Vista::toDec(int n)
{
  char b[12];
  itoa(n, b, 16);
  return (int) strtol(b, nullptr, 10);
}

void Vista::onStatus(char cbuf[])
{
  statusFlags.zone = (uint8_t) toDec(cbuf[0]);
  statusFlags.beeps = cbuf[1] & BIT_MASK_BYTE1_BEEP;
  statusFlags.night = ((cbuf[1] & BIT_MASK_BYTE1_NIGHT) > 0);
  statusFlags.fire = ((cbuf[2] & BIT_MASK_BYTE2_FIRE) > 0);
  statusFlags.systemFlag = ((cbuf[2] & BIT_MASK_BYTE2_SYSTEM_FLAG) > 0);
  statusFlags.ready = ((cbuf[2] & BIT_MASK_BYTE2_READY) > 0);
  statusFlags.inAlarm = ((cbuf[3] & BIT_MASK_BYTE3_IN_ALARM) > 0);
  statusFlags.acPower = ((cbuf[3] & BIT_MASK_BYTE3_AC_POWER) > 0);
  statusFlags.chime = ((cbuf[3] & BIT_MASK_BYTE3_CHIME_MODE) > 0);
  statusFlags.bypass = ((cbuf[3] & BIT_MASK_BYTE3_BYPASS) > 0);
  statusFlags.programMode = ((cbuf[3] & BIT_MASK_BYTE3_PROGRAM) > 0);

  // Some flags are only valid in messages about the system, and others only in messages about a zone
  if (statusFlags.systemFlag)
  {
    statusFlags.armedStay = ((cbuf[2] & BIT_MASK_BYTE2_ARMED_HOME) > 0);
    statusFlags.lowBattery = ((cbuf[2] & BIT_MASK_BYTE2_LOW_BAT) > 0);
    statusFlags.acLoss = ((cbuf[2] & BIT_MASK_BYTE2_AC_LOSS) > 0);
    statusFlags.instant = ((cbuf[3] & BIT_MASK_BYTE3_INSTANT) > 0);
    statusFlags.armedAway = ((cbuf[3] & BIT_MASK_BYTE3_ARMED_AWAY) > 0);
  }
  else
  {
    statusFlags.check = ((cbuf[2] & BIT_MASK_BYTE2_CHECK_FLAG) > 0);
    statusFlags.fireZone = ((cbuf[2] & BIT_MASK_BYTE2_ZONE_FIRE) > 0);
    statusFlags.alarm = ((cbuf[3] & BIT_MASK_BYTE3_ZONE_ALARM) > 0);
  }
}

// Copies the 32 characters in _tempPrompt to the two display lines
void Vista::onDisplay()
{
  for (char &c : _tempPrompt)
  {
    if ((uint8_t) c < 32 || (uint8_t) c > 126)
      c = ' ';
  }
  memcpy(statusFlags.prompt1, _tempPrompt, 16);
  memcpy(statusFlags.prompt2, _tempPrompt + 16, 16);
}

/**
 * Typical packet
 * positions 8 and 9 hold the report code
 * in Ademco Contact ID format
 * the lower 4 bits of 8 and both bites of 9
 * ["F9","43","0B","58","80","FF","FF","18","14","06","01","00","20","90"]}
 *
 * It seems that, for trouble indicators (0x300 range) the qualifier is flipped
 * where 1 means "new" and 3 means "restored"
 * 0x48 is a startup sequence, the byte after 0x48 will be 00 01 02 03
 // 1=new event or opening, 3=new restore or closing,6=previous still present
 */
void Vista::onLrr(char *cbuf)
{
  if (cbuf[2] == 0)
    return;
  char type = cbuf[3];
  char lcbuf[7];

  if (type == (char) 0x58)
  {
    int c = (((0x0f & cbuf[8]) << 8) | cbuf[9]);
    statusFlags.lrr.code = toDec(c);  // convert to decimal representation for correct code display
    statusFlags.lrr.qual = (uint8_t) (0xf0 & cbuf[8]) >> 4;
    statusFlags.lrr.data = toDec(((uint8_t) cbuf[12] >> 4) | ((uint8_t) cbuf[11] << 4));
    statusFlags.lrr.partition = (uint8_t) cbuf[10];
  }

  if (!lrrSupervisor)
    return;

  if (type == (char) 0x52 || type == (char) 0x48 || type == (char) 0x58)
  {
    // respond with only the cycle byte. This has no checksum
    lcbuf[0] = cbuf[1];
    sendBuffer(lcbuf, 1);
  }
  else  // 0x53
  {
    lcbuf[0] = (char) ((cbuf[1] + 0x40) & 0xFF);
    lcbuf[1] = (char) 0x04;
    lcbuf[2] = (char) 0x00;
    lcbuf[3] = (char) 0x00;
    // 0x08 is sent if we're in test mode
    // 0x0a after a test
    // 0x04 if you have network problems?
    // 0x06 if you have network problems?
    lcbuf[4] = (char) 0x00;
    _expectByte = lcbuf[0];
    ckSumSendBuffer(lcbuf, 5);
  }
}

bool Vista::setExpFault(int zone, bool fault)
{
  if (!_expander.expansionAddr || zone < EXPANDER_FIRST_ZONE || zone > EXPANDER_LAST_ZONE)
    return false;

  int channel = zone - EXPANDER_FIRST_ZONE;  // 0 to 7
  uint8_t bit = 0x80 >> channel;             // for the F7 poll response
  expanderType next = _expander;
  // For the F1 response. The upper 3 bits are the channel from 1 to 7, and 0 for the last one.
  // 0 = terminated(eol resistor), 0x08=open, 0x10 = closed (shorted)
  next.expFault = ((channel + 1) & 7) << 5 | (fault ? 0x8 : 0);
  next.expFaultBits = fault ? _expander.expFaultBits | bit : _expander.expFaultBits & ~bit;

  _expander.expFault = next.expFault;
  _expander.expFaultBits = next.expFaultBits;
  setNextFault(next);  // push to the pending queue
  return true;
}

// FA 04 20 F7 EB
// byte 1 is the binary position encoded expander address, 04 = address 1
// byte 2 is a seq byte, changes from 20 to 25 every request sequence
// byte 3 is F7 for poll, F1 for a msg request, 80 for a resend request and 00 for a relay command. A relay command has
// an extra data byte.
void Vista::onExp(char cbuf[])
{
  char type = cbuf[3];
  char seq = cbuf[2];
  char lcbuf[6];

  if (cbuf[1] != 0x04 || !_expander.expansionAddr)
    return;

  lcbuf[1] = (seq == 0x20 ? 0x34 : 0x31);
  lcbuf[2] = 0;
  if (type == 0xF1)
  {
    // response to our request. If there is no pending fault, use the current fault data instead
    expanderType currentFault = getNextFault();
    if (!currentFault.expansionAddr)
      currentFault = _expander;
    lcbuf[0] = currentFault.expansionAddr;
    lcbuf[3] = currentFault.expFault;  // we send out the current zone state
  }
  else if (type == 0xF7)
  {
    // periodic zone state poll (every 30 seconds)
    lcbuf[0] = (char) 0xF0;
    // byte 2: we simulate having a termination resistor so it stays zero for all zones
    // open zones - we send out the list of zone states. if 0 in both fields, means terminated
    lcbuf[3] = _expander.expFaultBits;
  }
  else if (type == 0x00 || type == 0x0D || type == 0x0A)
  {
    // relay
    _expander.relayState =
        cbuf[4] & 0x80 ? _expander.relayState | (cbuf[4] & 0x7f) : _expander.relayState & ((cbuf[4] & 0x7f) ^ 0xFF);
    lcbuf[0] = _expander.expansionAddr;
    lcbuf[3] = cbuf[4];
  }
  else
  {
    return;  // we don't acknowledge 0x80 or 0x81
  }

  ckSumSendBuffer(lcbuf, 4);
}

// ===================================================================================================
// Interrupts
//
// The panel holds the line low before each message, and the length of this pulse tells what follows:
//   more than 9 ms   sync. Keypads and modules can answer at the end of it
//   more than 4.6 ms message with its command byte at 2400 baud
//   more than 3 ms   message at 4800 baud
//
// Don't use a switch here: its jump table would be in flash, which can't be read while the flash is being written.
// ===================================================================================================

void IRAM_ATTR Vista::rxHandleISR()
{
  if (isrReadPin(_rxPin) == _invertRead)  // end of a low pulse
  {
    _highTime = micros();
    if (_lowTime)
      _lowTime = micros() - _lowTime;

    const unsigned long low = _lowTime;
    if (_rxState == sCmdData)
    {
      if (low > 10000)
      {
        _rxState = sSyncHigh;
        _syncTime = micros();
        _markPulse = 2;
      }
      else if (low > 4600)
      {
        _rxState = sCmdHigh;
        _is2400 = true;
        _markPulse = 2;
      }
    }
    else if (_rxState == sSyncInit || _rxState == sSyncLow)
    {
      if (low > 9000)
      {
        _syncTime = micros();
        // Ask the panel to read a pending expander fault. load(), because the compiler can put the function that
        // converts an atomic variable in flash, which an interrupt can't use while the flash is being written.
        if (_rxState == sSyncLow && _inFaultIdx.load() != _outFaultIdx.load())
          vistaSerial->write(0xFF ^ (0x01 << EXPANDER_ADDR), false, 4800);
        _rxState = sSyncHigh;
        _markPulse = 2;
      }
      else if (low > 3000)
      {
        if (_rxState == sSyncLow)
          _shortSync = false;
        _is2400 = low > 4600;
        _rxState = _is2400 ? sCmdHigh : sCmdData;
        _markPulse = 2;
      }
    }
    else if (_rxState == sCmdLow)
    {
      if (low >= 10000)
      {
        if (micros() - _syncTime < 90000)
          _shortSync = true;
        _syncTime = micros();
        _rxState = sSyncHigh;
      }
      else if (low > 4600)
      {
        _rxState = sCmdHigh;
        _is2400 = true;
      }
      else if (low > 3000)
      {
        // no cmdhigh pulse so we are getting a cmd at 4800 baud
        _rxState = sCmdData;
        _is2400 = false;
      }
      _markPulse = 2;
    }
    _lowTime = 0;
  }
  else
  {
    _lowTime = micros();
    const unsigned long high = _highTime ? micros() - _highTime : 0;

    if (_rxState == sSyncInit)
    {
      if (high > 40000)
        _rxState = sCmdLow;
    }
    else if (_rxState == sSyncHigh || (_rxState == sCmdData && high > 10000))
    {
      if (micros() - _syncTime < 175000 && !(_rxState == sSyncHigh && _shortSync))
        _rxState = sCmdLow;
      else
      {
        _rxState = sSyncLow;
        _okToSend = true;
      }
    }
    else if (_rxState == sCmdHigh)
      _rxState = high < 10000 ? sCmdData : sCmdLow;

    _highTime = 0;
  }
  if (_rxState == sCmdData || _highTime == 0)
    vistaSerial->rxRead();
}

void IRAM_ATTR Vista::txHandleISR()
{
  if (!_sending && _rxState != sSyncLow && (micros() - _syncTime > 10000))
    vistaSerialMonitor->rxRead();
}

// ===================================================================================================
// Device messages, received on the monitor pin
// ===================================================================================================

bool Vista::validChksum(char cbuf[], int start, int len)
{
  uint8_t chksum = 0;
  for (int x = start; x < len; x++)
    chksum += cbuf[x];
  return chksum == 0;
}

// Keeps the command that the panel just sent. We need it to decode the answer of the device.
void Vista::keepCmd(size_t size)
{
  memset(_extcmd, 0, OUTBUFSIZE);
  memcpy(_extcmd, _cbuf, size);
}

// Returns the packet as received for debugging, with the reason in byte 12:
//   0x77 checksum error, 0x72 unknown subcommand, 0x74 unknown RF message
size_t Vista::rejectPacket(char reason)
{
  memcpy(_extcmd, _extbuf, 7);
  _extcmd[12] = reason;
  return 13;
}

// Decodes the answer of a device in _extbuf to the command in _extcmd. The result is in _extcmd, and we return its size.
size_t Vista::decodePacket()
{
  _newExtCmd = true;
  // format 0xFA deviceid subcommand channel on/off
  if (_extcmd[0] == 0xFA)
  {
    if (!validChksum(_extbuf, 0, 5))
      return rejectPacket(0x77);

    char cmdtype = (_extcmd[1] & 1) ? _extcmd[4] : _extcmd[3];

    // get device id
    if (_extcmd[1] == 0x04)
      _extcmd[1] = EXPANDER_ADDR;
    else
    {
      uint8_t base = (_extcmd[1] & 1) ? 13 : 6;
      for (uint8_t i = 0; i < 8; i++)
      {
        if ((_extcmd[1] >> i) & 0x01)
        {
          _extcmd[1] = i + base;
          break;
        }
      }
    }

    if (cmdtype == 0xF1)
    {
      // expander channel update
      uint8_t zone = 0;  // stays zero if we have no zone expander data
      if (_extbuf[3])
      {
        uint8_t channel = _extbuf[3] >> 5;
        if (!channel)
          channel = 8;
        zone = EXPANDER_FIRST_ZONE - 1 + channel;
      }
      _extcmd[2] = cmdtype;  // copy subcommand to byte 2
      _extcmd[3] = zone;
      _extcmd[4] = ((_extbuf[3] >> 3) & 3) ? 1 : 0;  // fault
      _extcmd[5] = _extbuf[2];                       // relay data
      return 6;
    }
    if (cmdtype == 0xF7)
    {
      // expander poll request
      _extcmd[2] = cmdtype;
      _extcmd[3] = 0;
      _extcmd[4] = _extbuf[3];  // zone faults
      return 5;
    }
    if (cmdtype == 0x00 || cmdtype == 0x0D)
    {
      // relay channel update
      uint8_t channel = 0;
      switch (_extbuf[3] & 0x7f)
      {
        case 1:
          channel = 1;
          break;
        case 2:
          channel = 2;
          break;
        case 4:
          channel = 3;
          break;
        case 8:
          channel = 4;
          break;
        default:
          break;
      }
      _extcmd[2] = cmdtype;
      _extcmd[3] = channel;
      _extcmd[4] = _extbuf[3] & 0x80 ? 1 : 0;
      return 5;
    }
    return rejectPacket(0x72);
  }

  if (_extcmd[0] == 0xFB)
  {
    // 07 54 84 F3 5C 80 52
    // Check how many bytes are in RF message (stored in upper nibble of Byte 2)
    // We only care about 5 byte messages since that contains data about sensors
    uint8_t n_rf_bytes = _extbuf[1] >> 4;
    if (n_rf_bytes != 5)
      return rejectPacket(0x74);
    if (!validChksum(_extbuf, 0, n_rf_bytes + 2))
      return rejectPacket(0x77);

    _extcmd[1] = 4;  // number of data bytes
    // The 3rd, 4th, and 5th bytes have the sending device serial number, starting with the MSB
    _extcmd[2] = _extbuf[2] & 0xF;
    _extcmd[3] = _extbuf[3];
    _extcmd[4] = _extbuf[4];
    // 6th byte contains the sensor data
    // bit 1 - ?
    // bit 2 - Battery (0=Normal, 1=LowBat)
    // bit 3 - Heartbeat (Sent every 60-90min) (1 if sending heartbeat)
    // bit 4 - ?
    // bit 5 - Loop 3 (0=Closed, 1=Open)
    // bit 6 - Loop 2 (0=Closed, 1=Open)
    // bit 7 - Loop 4 (0=Closed, 1=Open)
    // bit 8 - Loop 1 (0=Closed, 1=Open)
    _extcmd[5] = _extbuf[5];
    return 6;
  }

  if (_extcmd[0] != 0)
    _extcmd[1] = 0;  // no device
  size_t len = _extIdx < OUTBUFSIZE - 2 ? _extIdx : OUTBUFSIZE - 2;
  memcpy(_extcmd + 2, _extbuf, len);  // buffer 0=cmd, 1=device, rest is tx data
  return len + 2;
}

bool Vista::getExtBytes()
{
  if (vistaSerialMonitor == nullptr)
    return false;

  while (vistaSerialMonitor->available())
  {
    uint8_t x = vistaSerialMonitor->read();
    if (_extIdx < OUTBUFSIZE)
      _extbuf[_extIdx++] = x;
    _markPulse = 0;  // reset pulse flag to wait for next inter msg gap
  }

  if (_extIdx == 0 || !_markPulse)
    return false;

  // ok, we are on the next pulse (gap) , lets decode the previous msg data
  pushExtBuffer();
  return true;
}

// Reports our own answer to the panel's last command, if we sent any
void Vista::pushOwnTx()
{
  if (_ownTx)
    pushExtBuffer();
}

// Decodes and queues what is in _extbuf
void Vista::pushExtBuffer()
{
  _ownTx = false;
  _newCmd = false;
  size_t size = decodePacket();
  pushCmdQueueItem(size, _extIdx);
  memset(_extbuf, 0, OUTBUFSIZE);
  _extIdx = 0;
}

// ===================================================================================================
// Panel messages
// ===================================================================================================

// Reads the next 4 characters of the display
void Vista::readPromptChars(int *gidx)
{
  readChars(4, _cbuf, gidx);
  if (_promptIdx + 4 <= 32)
    memcpy(_tempPrompt + _promptIdx, _cbuf + 1, 4);
  _promptIdx += 4;
}

// Call this at least every few milliseconds. Returns true if there was a message.
bool Vista::handle()
{
  _newCmd = false;
  _newExtCmd = false;

  if (vistaSerial == nullptr)
    return false;

  if (_rxState == sSyncLow && (micros() - _lowTime < 5000) && _okToSend && charAvail())
    writeChars();

  if (getExtBytes())
    return true;

  vistaSerial->setBaud(_is2400 ? 2400 : 4800);

  if (!vistaSerial->available())
    return false;

  uint8_t x = vistaSerial->read();
  int gidx = 0;
  memset(_cbuf, 0, CMDBUFSIZE);  // clear buffer mem

  if (_expectByte)
  {
    // If we did not get the expected byte, assume that this byte is another cmd
    const bool isExpected = x == _expectByte;
    _expectByte = 0;
    if (isExpected)
    {
      _cbuf[0] = 0x78;  // for flagging an expect byte found ok
      _cbuf[1] = x;
      pushCmdQueueItem(2);
      return true;
    }
  }

  _cbuf[gidx++] = x;

  // expander request command
  if (x == 0xFA)
  {
    vistaSerial->setBaud(4800);
    readChars(4, _cbuf, &gidx);  // dev id, seq, type and chksum
    if (_cbuf[3] == 0x00 || _cbuf[3] == 0x0D || _cbuf[3] == 0x0A)
      readChars(1, _cbuf, &gidx);  // 00 cmds use an extra byte
    keepCmd(6);
    const bool isValid = validChksum(_cbuf, 0, gidx);
    if (isValid)
      onExp(_cbuf);
    else
      _cbuf[12] = 0x77;
    _newCmd = isValid;
    pushCmdQueueItem(isValid ? gidx : 13);
    pushOwnTx();
    return true;
  }

  // First 4 characters of the display
  if (x == 0xFE && !statusFlags.programMode)
  {
    vistaSerial->setBaud(2400);
    _promptIdx = 0;
    readPromptChars(&gidx);
    statusFlags.backlight = ((_tempPrompt[0] & 0x80) > 0);
    _tempPrompt[0] &= 0x7F;
    return false;
  }

  // Next 4 characters of the display
  if (x == 0xFF)
  {
    vistaSerial->setBaud(2400);
    readPromptChars(&gidx);
    if (_promptIdx != 32)
      return false;
    _promptIdx = 0;
    onDisplay();
    _cbuf[0] = 0xFE;
    _newCmd = true;
    pushCmdQueueItem(gidx);
    return true;
  }

  // Display in program mode. This only keeps the text and doesn't report it, as in the earlier versions.
  if (x == 0xFE)
  {
    vistaSerial->setBaud(4800);
    readChars(32, _cbuf, &gidx);
    memcpy(_tempPrompt, _cbuf + 1, 32);
    onDisplay();
    return false;
  }

  // RF supervision
  if (x == 0xFB)
  {
    vistaSerial->setBaud(4800);
    readChars(4, _cbuf, &gidx);
    keepCmd(5);
    _newCmd = validChksum(_cbuf, 0, gidx);
    if (!_newCmd)
      _cbuf[12] = 0x77;
    pushCmdQueueItem(_newCmd ? gidx : 13);
    return true;
  }

  // Probably for communication devices. The format is like F9 (LRR), e.g.:
  //   F8 19 0A 5A 01 00 20 00 00 00 00 00 6A  (Vista 128)
  //   F8 20 30 C0 00 F8  (phone module, sent when its access code is set in *28)
  //   F8 20 20 80 48
  // The 3rd byte has the number of bytes that follow, including the checksum. After header 20 it's in the upper half
  if (x == 0xF8)
  {
    vistaSerial->setBaud(4800);
    readChars(2, _cbuf, &gidx);  // header and len byte
    const uint8_t lenByte = _cbuf[2];
    const int len = lenByte < 0x10 ? lenByte : lenByte >> 4;
    readChars(len, _cbuf, &gidx);
    keepCmd(8);
    _newCmd = len > 0 && gidx == len + 3 && validChksum(_cbuf, 0, gidx);
    if (!_newCmd)
      _cbuf[12] = 0x77;
    pushCmdQueueItem(_newCmd ? gidx : 13);
    return true;
  }

  // Long Range Radio (LRR)
  if (x == 0xF9)
  {
    vistaSerial->setBaud(4800);
    readChars(2, _cbuf, &gidx);  // cycle and len
    const int len = _cbuf[2];
    const bool isValid = readChars(len, _cbuf, &gidx, 30) && gidx == len + 3 && validChksum(_cbuf, 0, gidx);
    keepCmd(6);
    if (isValid)
      onLrr(_cbuf);
    else
      _cbuf[12] = 0x77;
    _newCmd = isValid;
    pushCmdQueueItem(isValid ? gidx : 13);
    pushOwnTx();
    return true;
  }

  // unknown
  if (x == 0xF0)
  {
    vistaSerial->setBaud(4800);
    readChars(1, _cbuf, &gidx);
    keepCmd(2);
    _newCmd = true;
    pushCmdQueueItem(gidx);
    return true;
  }

  // Status flags. This message has no command byte: the first byte is the zone
  if (x < 0xF0)
  {
    vistaSerial->setBaud(2400);
    readChars(STATUSCMDBYTES, _cbuf, &gidx);
    onStatus(_cbuf);
    _promptIdx = 0;
    _newCmd = true;
    pushCmdQueueItem(gidx);
    return true;
  }

  return false;
}
