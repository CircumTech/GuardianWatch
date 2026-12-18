# Guardian Watch 05 | desktop fit study

Open GuardianWatch.FCStd in FreeCAD 1.0 or later. Use V,F to fit the assembly. Toggle a group with the spacebar. Exploded.FCStd separates the same parts and is for illustration. GuardianWatch.step contains the physical solids without the screen graphics, hierarchy or colour. Units are mm. The dial text and heart rate are sample artwork.

FreeCAD parts are editable solid features with placements, not a constrained sketch history. To change generated dimensions, use a separate extracted copy of this folder, edit Rebuild.FCMacro and run it from FreeCAD. The macro regenerates the native documents, mesh geometry, step, STL parts, mass list and overlap result in that copy, overwriting those outputs. It depends on KiCad/BOM.csv and pads.txt. The dial uses DejaVu Sans Bold with optional font fallbacks. Set GW_DIR to the extracted directory if your macro launcher does not provide __file__. Large changes require re-positioning related features. The KiCad project, renderings and review PDF are independent of macro execution.

## What to make first

1. Inspect the full assembly and the PCB together. Print unpowered fit parts only. The Print folder contains eight STL meshes in mm. Midcase and Backplate target PA12. The thin bezel is a design reference for a bonded trim ring. The crown guard and slide cap represent a switch, not a rotary encoder. The flexible band requires elastomer, and the black optical seal requires compliant opaque stock. Select skin-contact materials with supporting evidence before considering wear. Keep the 1.22 mm pilot and 1.28 mm lug bores subject to drill and thread trials. No waterproofing claim.
2. Check an empty housing with a 40 x 1 mm dummy disc, sample buttons, spring bars, strap and USB plug. Use inert dummy masses before fitting any electronics. Four raised stops meet the board with zero nominal axial play, leaving no production tolerance allowance. Set compliant retention or clearance after measuring the first parts. Evaluate the rear standoffs, slide retention and button travel. Confirm a complete tuck cycle and check the stud and end-bar tear resistance.
3. Trial-fit the board from the back before closing the top. Thread and latch the panel flex before bonding the crystal. The flex represents a routing corridor only and ends at the connector mouth. Its actual length, contact side, pin order and bend zones must be checked. Confirm connector insertion tooling access and clearance over USB through-hole tails. Bond the optical window and position the daughterboard on the two foam lands. The PPG, regulator breakout, buzzer, slide switch, antenna and protected cell require actual parts and wiring development. There is no standalone PPG breakout design included. The temperature IC is internal. No ECG electrodes or cable port are present.
4. The simulated battery body, front-end package solids, LED graphics and antenna are envelopes. Wires, solder fillets, actual cell expansion, coax, thread flanks, production adhesive and sealing details are outside the clearance check. Do not use the nominal mass or battery capacity to select an unverified cell. See KiCad/README.md for electrical limits, sources and simulator tests. Do not build, charge or wear a powered unit from this package without further review and validation.

## Files and checks

- Mass.csv contains allowances and assumed material densities. The band and screws are included. Endurance.xlsx takes measured *battery-side* current to avoid double counting converter losses.
- check.json records broad-phase candidate count and intersecting physical pairs. CAD testing uses positive common volume over 0.0001 cubic mm. Mating and contact faces can touch. The check excludes display artwork, manufacturing tolerances and motion.
- The KiCad folder is the Rev 0.5 assembly variant of Rev 0.4. R12 and R18 are intentionally unpopulated. No additional patient protection is claimed. Keep the internal J2 pads unwired. No new physical bench results, material qualification, fatigue tests, clinical conclusions or manufacturing release are provided.
- The review PDF has the face, wrist side, exploded stack, assumptions, test plan, schematic and four copper plots. The plots are in front, ground, supply, bottom order.

## Additional references

- Hirose FH12 bottom-contact connector https://www.hirose.com/en/product/p/CL0586-0530-1-55
- Panel and related bottom-contact connector https://www.first-components.com/en/wf0128-240240bd0p0-fc
- Analog Devices AD8232 evaluation circuit context https://www.analog.com/media/en/technical-documentation/user-guides/AD8232-EVALZ_UG-514.pdf
