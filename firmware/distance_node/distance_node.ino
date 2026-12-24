// Distance node: ESP32 + MCP2515 + VL53L0X
// Sends the distance in mm as ID 0x201 and prints motion readings from ID 0x200.
#include <Wire.h>
#include <SPI.h>
#include <mcp_can.h>
#include <Adafruit_VL53L0X.h>

#define CS_PIN 5
MCP_CAN CAN(CS_PIN);
Adafruit_VL53L0X lox;

void setup() {
  Serial.begin(115200);
  Wire.begin(21, 22);                // SDA, SCL
  SPI.begin(18, 19, 23, CS_PIN);     // SCK, MISO, MOSI, CS

  if (!lox.begin()) { Serial.println("VL53L0X NOT FOUND"); while (1); }

  if (CAN.begin(MCP_ANY, CAN_500KBPS, MCP_8MHZ) != CAN_OK) { Serial.println("MCP FAIL"); while (1); }
  CAN.setMode(MCP_NORMAL);
  Serial.println("VL53 Node Ready");
}

void loop() {
  VL53L0X_RangingMeasurementData_t m;
  lox.rangingTest(&m, false);

  uint8_t data[2] = {0xFF, 0xFF}; // 0xFFFF = invalid
  if (m.RangeStatus == 0) {
    uint16_t mm = m.RangeMilliMeter;
    data[0] = (mm >> 8) & 0xFF; data[1] = mm & 0xFF;
  }

  // Send and check status
  byte sendStatus = CAN.sendMsgBuf(0x201, 0, 2, data);
  if (sendStatus == CAN_OK) {
    Serial.print("Sent VL53 ID 0x201: ");
    if (data[0]==0xFF && data[1]==0xFF) Serial.println("INVALID");
    else {
      uint16_t v = ((uint16_t)data[0] << 8) | data[1];
      Serial.print(v); Serial.println(" mm");
    }
  } else {
    Serial.print("VL53 Send Failed, status: "); Serial.println(sendStatus);
  }

  // Receive & decode MPU6050 (ID 0x200)
  while (CAN.checkReceive() == CAN_MSGAVAIL) {
    unsigned long rxId; byte len; byte buf[8];
    CAN.readMsgBuf(&rxId, &len, buf);
    if (rxId == 0x200 && len == 6) {
      int16_t ax = (int16_t)((buf[0] << 8) | buf[1]);
      int16_t ay = (int16_t)((buf[2] << 8) | buf[3]);
      int16_t az = (int16_t)((buf[4] << 8) | buf[5]);
      Serial.print("MPU Accel ax="); Serial.print(ax);
      Serial.print(" ay="); Serial.print(ay);
      Serial.print(" az="); Serial.println(az);
    }
  }

  delay(100); // adjust sample rate if needed
}
