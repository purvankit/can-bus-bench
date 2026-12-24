// Motion node: ESP32 + MCP2515 + MPU6050
// Sends acceleration as ID 0x200 and prints distance readings from ID 0x201.
#include <Wire.h>
#include <SPI.h>
#include <mcp_can.h>
#include <MPU6050.h>

#define CS_PIN 5
MCP_CAN CAN(CS_PIN);
MPU6050 mpu;

void setup() {
  Serial.begin(115200);
  Wire.begin(21, 22);
  SPI.begin(18, 19, 23, CS_PIN);

  mpu.initialize();
  if (!mpu.testConnection()) { Serial.println("MPU6050 NOT FOUND"); while (1); }

  if (CAN.begin(MCP_ANY, CAN_500KBPS, MCP_8MHZ) != CAN_OK) { Serial.println("MCP FAIL"); while (1); }
  CAN.setMode(MCP_NORMAL);
  Serial.println("MPU Node Ready");
}

void loop() {
  int16_t ax, ay, az, gx, gy, gz;
  mpu.getMotion6(&ax, &ay, &az, &gx, &gy, &gz);

  uint8_t data[6] = {
    (uint8_t)(ax >> 8), (uint8_t)(ax & 0xFF),
    (uint8_t)(ay >> 8), (uint8_t)(ay & 0xFF),
    (uint8_t)(az >> 8), (uint8_t)(az & 0xFF)
  };
  CAN.sendMsgBuf(0x200, 0, 6, data);  // ID for MPU6050 accel

  // Receive & decode VL53L0X (ID 0x201)
  while (CAN.checkReceive() == CAN_MSGAVAIL) {
    unsigned long rxId; byte len; byte buf[8];
    CAN.readMsgBuf(&rxId, &len, buf);
    if (rxId == 0x201 && len == 2) {
      uint16_t mm = (uint16_t)((buf[0] << 8) | buf[1]);
      Serial.print("VL53 Distance (mm): ");
      if (mm == 0xFFFF) Serial.println("invalid"); else Serial.println(mm);
    }
  }

  delay(100);
}
