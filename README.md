# ARMB: Automated River Monitoring Buoy

A battery-powered buoy that monitors river water quality, built around an ESP32. It reads four water sensors and its own battery voltage, and prints the results over USB serial. For now that is all it does: there is no logging, wireless or cloud part yet.

This repo holds the ESP32 code and the KiCad files for the circuit board.

## How it fits together

```
 14.6 V charger ──> 12 V LiFePO4 battery ──┬──> 12 V to 5 V converter ──> ESP32, MAX485
                                           ├──> sensor power
                                           └──> battery voltage check ──> ESP32

 TDS ───────┐
 pH ────────┤  shared RS485 pair (A/B)
 DO ────────┼───────────────────────────> MAX485 ──> ESP32 ──> USB serial
 Turbidity ─┘
```

All four sensors share the same two data wires and speak Modbus. Each one has its own ID, so the ESP32 asks them one at a time and only the sensor with that ID answers. The MAX485 chip converts between RS485 and the ESP32's serial pins.

The battery is measured through a small divider that the ESP32 switches on only while reading, so it doesn't drain the battery the rest of the time.

## What's where

```
ESP Codes/            Arduino sketches, one per folder
Circuit Schematic/    KiCad project (open armb/armb.kicad_pro)
```

**The main program**

| Sketch | Use |
|---|---|
| `All_Sensors` | Reads every sensor plus the battery. This is the one that runs on the device. |

**One sensor at a time**, for checking a sensor on its own:

| Sketch | Use |
|---|---|
| `TDS_Calc` | Dissolved solids |
| `pH_calc` | pH, and also pH calibration |
| `DO_calc` | Dissolved oxygen |
| `Turbidity_calc` | Turbidity |
| `Reading_Battery` | Battery voltage and rough charge level |

**Setup tools**, mostly needed when adding a new sensor:

| Sketch | Use |
|---|---|
| `Test_ID` | Finds which ID a sensor is using |
| `Change_ID` | Gives a sensor a new ID |
| `Scan_Register` | Shows the raw values a sensor returns |

## Sensors

| Sensor | ID | Baud |
|---|---|---|
| TDS | 1 | 9600 |
| pH | 2 | 4800 |
| Dissolved oxygen | 3 | 9600 |
| Turbidity | 4 | 4800 |

IDs are saved inside the sensors, not in our code. A replacement sensor usually arrives as ID 1, so connect it alone and change its ID before adding it to the others.

On the circuit board, all four sensor connectors supply battery voltage directly (about 13 V, not 5 V). The pH sensor (7–30 V) and the DO sensor have both been checked at this voltage. If you swap in a different sensor, check its label or manual first. Don't run the pH sensor from 5 V.

## Pins

All sketches use the same wiring:

| Function | Pin |
|---|---|
| RS485 receive (RO) | GPIO16 |
| RS485 transmit (DI) | GPIO5 |
| RS485 direction (RE + DE joined) | GPIO17 |
| Battery check enable | GPIO25 |
| Battery voltage | GPIO34 |

The MAX485 runs on 5 V but the ESP32's pins are 3.3 V, so RO must go through a resistor divider (10k/20k) before GPIO16.

## Running it

1. Install the Arduino IDE with the **esp32** board package and the **ModbusMaster** library.
2. Open a sketch, choose **ESP32 Dev Module** and the right COM port, and upload.
3. Open the Serial Monitor at **115200** baud.

In `All_Sensors`, some sensor blocks inside `loop()` may be commented out from testing. Uncomment the ones you have connected.

## When a sensor doesn't answer

An error of `0xE2` means no reply at all. Check these in order:

1. The sensor has power at the right voltage, and all grounds are joined.
2. The A and B wires aren't swapped.
3. The pins in the sketch match the wiring.
4. The ID and baud rate are right, and no two sensors share an ID.
5. It works when it is the only sensor connected.

If `Test_ID` finds nothing, that doesn't prove the sensor is dead. It only tries 4800 baud and one type of request. The TDS and DO sensors use 9600, and the DO sensor doesn't support that request type at all; use `DO_calc` for it.

If uploading fails, close the Serial Monitor. Only one program can use the COM port at a time.

## Calibrating pH

Upload `pH_calc`, set the Serial Monitor line ending to **Newline**, then:

1. Put the probe in pH 4.01 buffer, wait for `steady`, and send `cal4`.
2. Rinse it, put it in pH 9.18 buffer, wait for `steady`, and send `cal9`.

The calibration is saved in the sensor. The sketch refuses to calibrate if the probe's signal is too weak, because that means the probe has a problem that calibration would only hide. Keep the tip in KCl storage solution when it isn't in use, and don't let it dry out.

## Current state

*Last updated: 31 December 2026.*

- **pH probe:** the electrode is giving only about 10% of its normal signal, so **don't trust its readings yet**. It is being treated with an acid and KCl soak, and may need replacing.
- **`All_Sensors`:** only the battery and pH are switched on at the moment. TDS, DO and turbidity are commented out.
- **Circuit board:** first version of the schematic and layout.
