# Guardian Watch • Rev 0.5 | engineering prototype

Open GuardianWatch.kicad_pro in KiCad 10 with the standard footprint libraries installed. Preserve the local library tables and GW.pretty. The symbol library is local. J1 uses KiCad's Hirose FH12 18-way geometry with separate mechanical pad IDs. KiCad library assets are under CC BY-SA 4.0 with the KiCad library exception (https://www.kicad.org/libraries/license/). The schematic and PCB supersede the abstract pin numbers of Rev 0.2. Do not reuse the old board or assume earlier firmware pin assignments.

## Scope and limits

This is a routed controller design for engineering review. No hardware has been tested. Hold PCBWay orders, battery connection, use on people and product release. There is no patient isolation. J2 accepts a bench simulator only, even on battery power. No electrode jack or ECG analog front end is integrated into this board.

The circle is 40 mm in diameter at (100,100) mm, 1 mm nominal, with F.Cu and B.Cu routing, In1 ground and In2 VDD318. Review the dielectric stack with the fabricator. Minimum rules in mm are 0.15 track and clearance, 0.18 hole-to-copper clearance, 0.20 drill and 0.30 edge clearance. Routing vias are 0.50/0.25. U1 includes 0.20 mm thermal holes. Confirm process, via treatment, paste apertures, assembly access and strain relief. No case fasteners are included. The case must retain the PCB.

The BOM lists one row per reference and design coordinates. It is not an approved vendor list or placement file. Review means select and verify the exact order code. Use 1% resistors except R16 and R17 and check capacitor effective capacitance at bias, voltage ratings and package availability. Verify L1 saturation current against the regulator peak switch limit. Review U4's generic exposed-pad land pattern against the purchased MAX30205 package.

## Wiring

Each wire pad is 1 x 1.6 mm on 1.5 mm pitch. Pin order is numerical. Use interface_register.csv for the complete map. The slash in PCB net names denotes schematic sheet scope. A dash in the register means deliberately unconnected.

|Port|Pads in order starting at 1|External hardware required|
|---|---|---|
|J2|ECG_IN, GND, VDD318|Simulated AD8232 analog output only. Verify ADC range, filtering and input protection.|
|J3|PPG_INT, SCL, SDA, GND, VDD318|Regulated, level-shifted MAX30101 assembly. Check pullups and optical seal.|
|J4|VSYS, REG_EN|Maintained switch. Open disables the converter while charging remains available. A momentary button requires a latch redesign.|
|J6|TS, GND, VBAT|Protected 4.2 V termination 1S pack with matched thermistor to ground. Verify polarity.|
|J9|BUZZ, GND, VDD318|Active buzzer module with logic driver.|
|J10|GND, BOOT, EN|Service fixture for boot and reset.|
|J8|USB-C|USB4105. Verify insertion clearance and through-hole tabs at the rounded edge.|

U1 uses the external antenna 02U variant to avoid placing a PCB antenna under the panel. Source a compatible coax antenna and validate RF performance against the wrist and enclosure. GPIO8 backlight gate, GPIO0 ECG, 1 buzzer, 3 PPG interrupt, 4 SCK, 5 MOSI, 6 CS, 7 DC, 10 LCD reset, 18 D-, 19 D+, 20 SDA, 21 SCL. Check boot UART traffic on the I2C pins and straps on 2, 8 and 9. U4 sits on the back with all address pins low. Measure errors caused by radio and charging heat before interpreting temperature.

## Display hold

Use the Winstar WF0128-240240BD#0P0-FC panel, without a breakout. Its 35.60 x 37.74 mm envelope does not prove circular enclosure fit. Check the 18-way 0.5 mm FPC against the candidate FH12-18S-0.5SH(55), including stiffener, contacts, pin 1, latch clearance and tail fold. Insulate against J8 tabs. The tail must clear U4 and the battery. J1 pin 14 goes to TP3. See the switched backlight circuit below.

R14 is now a fitted zero-ohm link to the common VDD318 supply. Do not substitute the Rev 0.3 fixed regulator. R16 is 536 kOhm and R17 is 100 kOhm, both 0.1%. U3 pin 7 is high for forced PWM. Using 0.495 to 0.505 V feedback, Vout = Vfb x (1 + R16/R17) gives 3.18 V nominal and 3.143 to 3.217 V with resistor and reference tolerances alone. This excludes transient overshoot, load droop, temperature drift, feedback leakage and distribution losses. Check 3.0 to 3.3 V at U1, J1 and U4 during radio bursts and startup. Confirm the full load budget over cell discharge. The ESP32 module calls for a supply capable of at least 500 mA before counting external loads. Do not assume the converter can deliver this at minimum battery voltage.

R18 is DNP. The proposed low-side switch is VSYS through R18 to J1 pin 7 and J1 pin 8 through Q1 to ground. TP1 and TP2 are accessible for probing. GPIO8 is pulled high at reset, so the backlight may flash if populated. Drive low after boot. Check straps with Q1 attached. Confirm the supplier's LED topology, forward voltage range and allowable current before choosing R18. The 1 kOhm marking is a provisional bench value only. Verify (VSYS_max - Vf_min)/R_min and resistor dissipation, MOSFET operation at actual gate voltage and brightness at minimum VSYS. PWM cannot make up missing voltage headroom. Use a regulated boost LED driver in a later revision if the string requires it. Do not attach an external source across the assembled switch.

D1 to D5 use TI DPY0002A on the rear. Pin 1 connects to D+, D-, CC1, CC2 and VBUS respectively. Pin 2 returns to GND. These shunt devices address ESD only. They do not provide sustained overvoltage or overcurrent protection. Verify ground loop inductance and USB behavior with the actual stack and cable. Do not apply elevated USB PD voltages.

## Bench sequence after design review

1. Cross-check connector polarity, resistor values, component drawings, shorts and exposed pads. Review ESD and fault protection at all external ports. USB D+/D- share a corridor but have no impedance or skew certification. Check return currents and test D1 through D5 before field use.
2. Start with the cell and display absent, J4 open, a current-limited laboratory source and appropriate test fixture. Verify VBUS, TP8 VSYS and TP7 ground. Close J4 and check TP6 VDD318, startup, ripple and temperature. Inspect switching loops, feedback sense and thermal paths. Stop on abnormal draw or heating.
3. Use a battery simulator and NTC emulator to check power switchover and charge termination. U2 EN2 low and EN1 high select USB500. R10 does not select the active input limit in that mode. Verify source authorization before drawing that current. R9 targets approximately 151 mA (890/5900 A). TMR and ITERM use open-pin defaults. Verify the complete charge profile, temperature limits, cell rating and simultaneous radio loads before approving a pack. TP4 and TP5 are open-drain status probes and require external pullups.
4. Validate USB programming, boot, radio peak loads, I2C and SPI using test fixtures. Confirm signal levels with a scope. Check display mechanics using a physical sample. Validate the ECG path with a simulator only.

## Verification and references

KiCad 10.0.8 reports are included. Repeat from the project directory with kicad-cli sch erc GuardianWatch.kicad_sch and kicad-cli pcb drc --refill-zones --schematic-parity GuardianWatch.kicad_pcb. Custom symbols use mostly passive pin types, so ERC coverage of drive and supply faults is limited. DRC does not verify missing circuits or external assemblies. No production files are issued.

- Panel https://www.first-components.com/en/Attachment/DownloadFile?downloadId=68865
- Charger https://www.ti.com/lit/ds/symlink/bq24074.pdf
- Converter https://www.ti.com/lit/ds/symlink/tps63030.pdf
- Temperature https://www.analog.com/media/en/technical-documentation/data-sheets/MAX30205.pdf
- Module https://www.espressif.com/sites/default/files/documentation/esp32-c3-wroom-02_datasheet_en.pdf
- USB protection https://www.ti.com/lit/ds/symlink/tpd1e05u06.pdf
- Switch https://www.onsemi.com/pdf/datasheet/bss138-d.pdf
TP3 uses a 0.50 mm probe pad. The other test pads are 1.00 mm. The file guardian_rev05.h is a pin definition header only. Check driver initialization and boot behavior on a fixture.
Rev 0.5 assembly change: omit R12 to disconnect J2 pin 1 from GPIO0. Leave J2 unwired and inaccessible. Ground and power remain present on the internal pads. This is feature removal, not galvanic isolation. There is no human ECG path in this watch.
