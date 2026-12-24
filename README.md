# CAN bus bench

Cars pass messages between their parts over a shared pair of wires called a CAN bus. Nothing on it checks who sent a message. This is a tiny version on a breadboard, made to see what that looks like in practice.

![Two ESP32 boards, two CAN modules and sensors on a breadboard](docs/bench.jpg)

## What's here

| Folder | What it is |
|---|---|
| `firmware/distance_node` | ESP32 that sends readings from a VL53L0X distance sensor |
| `firmware/motion_node` | ESP32 that sends readings from an MPU6050 motion sensor |
| `firmware/bridge` | ESP32 that prints every frame to USB, and can send or flood frames on request |
| `tools/log_can.py` | Saves what the bridge prints to a CSV file |
| `tools/find_attacks.py` | Looks for floods and replays in a CSV file |
| `data/capture.csv` | 2,118 frames recorded from the bench |

## Try it without hardware

Python 3 is enough:

```
python tools/find_attacks.py data/capture.csv
```

```
2118 frames over 604 s

flood     28.8 s to   34.4 s    617 frames  0x101
replay    60.4 s to   64.9 s     31 frames  0x101
flood    557.4 s to  564.5 s    790 frames  0x101
replay   582.2 s to  598.1 s    107 frames  0x101
```

A flood is a burst of frames that crowds the bus. A replay is old frames sent again.

## Try it with hardware

- 2 or 3 ESP32 boards, each with an MCP2515 CAN module (8 MHz crystal)
- CAN_H to CAN_H, CAN_L to CAN_L, and a 120 ohm resistor at each end of the bus
- SPI pins: SCK 18, MISO 19, MOSI 23, CS 5. I2C pins for the sensors: SDA 21, SCL 22
- Arduino libraries: `mcp_can` (Cory J. Fowler), `Adafruit_VL53L0X`, `MPU6050`

Record with `pip install pyserial`, then `python tools/log_can.py --port COM7`.

The bridge takes commands over USB at 115200 baud:

```
SEND 0x200 A1B2        send one frame
FLOOD 0x200 200 5      send 200 frames a second for 5 seconds
STOPFLOOD              stop early
```

## Limits

- The two checks are simple rules with fixed thresholds. A sensor that keeps sending the same value looks like a replay.
- They do not catch spoofing, where a fake frame uses a real ID at a normal rate.
- The capture was made with test payloads and an earlier receiver sketch. It has a quiet gap of about 7 minutes in the middle.
- Use this on your own bench only, never on a real vehicle.
