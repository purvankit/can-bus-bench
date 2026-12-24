"""Save CAN frames printed by the bridge to a CSV file.

    python tools/log_can.py --port COM7 --out my_capture.csv

Stop with Ctrl+C.
"""
import argparse
import csv


def parse(line):
    """Turn 'RX,<micros>,0x<id>,<len>,<hex>' into a CSV row, or None for other lines."""
    parts = line.strip().split(",")
    if len(parts) != 5 or parts[0] != "RX":
        return None
    try:
        data = bytes.fromhex(parts[4])
        if len(data) != int(parts[3]):
            return None
        return [int(parts[1]), hex(int(parts[2], 16)), len(data), "[" + ";".join(map(str, data)) + "]"]
    except ValueError:
        return None


def main():
    import serial  # from pyserial

    ap = argparse.ArgumentParser()
    ap.add_argument("--port", required=True)
    ap.add_argument("--baud", type=int, default=115200)
    ap.add_argument("--out", default="my_capture.csv")
    args = ap.parse_args()

    with serial.Serial(args.port, args.baud, timeout=1) as ser, open(args.out, "w", newline="") as f:
        out = csv.writer(f)
        out.writerow(["timestamp_us", "can_id", "len", "data_list"])
        n = 0
        try:
            while True:
                row = parse(ser.readline().decode("utf-8", errors="ignore"))
                if row:
                    out.writerow(row)
                    n += 1
        except KeyboardInterrupt:
            print(f"Saved {n} frames to {args.out}")


if __name__ == "__main__":
    main()
