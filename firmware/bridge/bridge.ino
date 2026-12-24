/*
  Bridge: ESP32 + MCP2515
  - Logs CAN frames from MCP2515 to Serial as CSV:
      RX,<micros>,0xID,DLC,HEXDATA
  - Accepts simple serial commands from PC:
      SEND <hex_id> <hex_data>        e.g. SEND 0x200 A1B2
      FLOOD <hex_id> <rate_hz> <sec>  e.g. FLOOD 0x200 200 5
      STOPFLOOD                        stops ongoing flood
      PING                             replies PONG
  - Uses VSPI default pins: SCK=18, MISO=19, MOSI=23, CS=5
*/

#include <SPI.h>
#include <mcp_can.h>

#define CS_PIN 5
MCP_CAN CAN(CS_PIN);

// Flood state
volatile bool floodActive = false;
unsigned long floodIntervalMicros = 0;
unsigned long floodEndMicros = 0;
uint32_t floodId = 0;
uint8_t floodDlc = 8;
uint8_t floodPayload[8];

String serialBuf = "";

void setup() {
  Serial.begin(115200);
  while (!Serial) { delay(1); }

  // Initialize SPI (VSPI default pins)
  SPI.begin(18, 19, 23, CS_PIN); // SCK, MISO, MOSI, SS (CS pin)
  delay(10);

  if (CAN.begin(MCP_ANY, CAN_500KBPS, MCP_8MHZ) == CAN_OK) {
    Serial.println("BRIDGE_OK");
  } else {
    Serial.println("BRIDGE_FAIL");
    while (1) delay(1000);
  }
  CAN.setMode(MCP_NORMAL);
  Serial.println("timestamp_us,id,dlc,data_hex"); // header (optional)
}

void sendCAN(uint32_t id, const uint8_t *data, uint8_t len) {
  CAN.sendMsgBuf(id, 0, len, (byte *)data);
}

String toHex(const uint8_t *data, uint8_t len) {
  String s = "";
  const char hexChars[] = "0123456789ABCDEF";
  for (uint8_t i=0;i<len;i++) {
    uint8_t hi = (data[i] >> 4) & 0x0F;
    uint8_t lo = data[i] & 0x0F;
    s += hexChars[hi];
    s += hexChars[lo];
  }
  return s;
}

void processSerialLine(String line) {
  line.trim();
  if (line.length() == 0) return;
  int idx = line.indexOf(' ');
  String cmd = (idx==-1) ? line : line.substring(0, idx);
  cmd.toUpperCase();

  if (cmd == "PING") {
    Serial.println("PONG");
    return;
  }

  if (cmd == "SEND") {
    // format: SEND <hex_id> <hex_data>
    String rest = line.substring(idx+1); rest.trim();
    int idx2 = rest.indexOf(' ');
    if (idx2 == -1) { Serial.println("ERR SEND SYNTAX"); return; }
    String idStr = rest.substring(0, idx2);
    String dataStr = rest.substring(idx2+1);
    uint32_t id = (uint32_t) strtol(idStr.c_str(), NULL, 0);
    int len = dataStr.length();
    if (len % 2 != 0) { Serial.println("ERR DATA HEX"); return; }
    uint8_t buf[8] = {0};
    uint8_t bcount = 0;
    for (int i=0;i<len;i+=2) {
      if (bcount >= 8) break;
      char h = dataStr.charAt(i);
      char l = dataStr.charAt(i+1);
      int hi = (h>='0'&&h<='9') ? h-'0' : (toupper(h)-'A'+10);
      int lo = (l>='0'&&l<='9') ? l-'0' : (toupper(l)-'A'+10);
      buf[bcount++] = (hi<<4) | (lo & 0x0F);
    }
    sendCAN(id, buf, bcount);
    Serial.print("SENT,");
    Serial.print(micros());
    Serial.print(",");
    Serial.print("0x");
    Serial.print(id, HEX);
    Serial.print(",");
    Serial.print(bcount);
    Serial.print(",");
    Serial.println(toHex(buf, bcount));
    return;
  }

  if (cmd == "FLOOD") {
    // FLOOD <hex_id> <rate_hz> <seconds>
    String rest = line.substring(idx+1); rest.trim();
    int i1 = rest.indexOf(' ');
    int i2 = (i1==-1) ? -1 : rest.indexOf(' ', i1+1);
    if (i1==-1 || i2==-1) { Serial.println("ERR FLOOD SYNTAX"); return; }
    String idStr = rest.substring(0, i1);
    String rateStr = rest.substring(i1+1, i2);
    String durStr = rest.substring(i2+1);
    uint32_t id = (uint32_t) strtol(idStr.c_str(), NULL, 0);
    int rate = atoi(rateStr.c_str());
    int dur = atoi(durStr.c_str());
    if (rate <= 0 || dur <= 0) { Serial.println("ERR FLOOD ARGS"); return; }
    floodId = id;
    floodIntervalMicros = 1000000UL / (unsigned long)rate;
    floodEndMicros = micros() + (unsigned long)dur * 1000000UL;
    for (uint8_t i=0;i<8;i++) floodPayload[i] = (uint8_t)random(0,256);
    floodActive = true;
    Serial.print("FLOOD_STARTED,");
    Serial.print("0x");
    Serial.print(id, HEX);
    Serial.print(",");
    Serial.print(rate);
    Serial.print(",");
    Serial.println(dur);
    return;
  }

  if (cmd == "STOPFLOOD" || cmd == "STOP") {
    floodActive = false;
    Serial.println("FLOOD_STOPPED");
    return;
  }

  Serial.println("ERR UNKNOWN_CMD");
}

void loopSerial() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') {
      if (serialBuf.length() > 0) {
        processSerialLine(serialBuf);
        serialBuf = "";
      }
    } else {
      serialBuf += c;
      if (serialBuf.length() > 256) serialBuf = serialBuf.substring(0,256);
    }
  }
}

void loop() {
  // 1) drain serial commands
  loopSerial();

  // 2) process incoming CAN frames and print them
  if (CAN.checkReceive() == CAN_MSGAVAIL) {
    unsigned long rxId;
    unsigned char len;
    unsigned char buf[8];
    CAN.readMsgBuf(&rxId, &len, buf);
    unsigned long ts = micros();
    Serial.print("RX,");
    Serial.print(ts);
    Serial.print(",0x");
    Serial.print(rxId, HEX);
    Serial.print(",");
    Serial.print(len);
    Serial.print(",");
    Serial.println(toHex(buf, len));
  }

  // 3) handle flood if active
  if (floodActive) {
    unsigned long now = micros();
    static unsigned long lastSent = 0;
    if (now >= floodEndMicros) {
      floodActive = false;
      Serial.println("FLOOD_FINISHED");
    } else if ((now - lastSent) >= floodIntervalMicros) {
      uint8_t pkt[8];
      for (uint8_t i=0;i<8;i++) pkt[i] = (uint8_t)random(0,256);
      sendCAN(floodId, pkt, 8);
      lastSent = now;
    }
  }
}
