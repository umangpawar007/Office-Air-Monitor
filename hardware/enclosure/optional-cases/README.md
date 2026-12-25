# Optional cases: Arcade, Radio, Tower

Three alternatives to the main [Pebble case](../README.md) for the same hardware and wiring. The Pebble stays the main case.

**State: designed and checked in CAD, and sliced for a Bambu Lab A1 mini. Not printed or fitted yet.**

| Arcade | Radio | Tower |
|---|---|---|
| ![Arcade](arcade/renders/01_front.png) | ![Radio](radio/renders/01_front.png) | ![Tower](tower/renders/01_front.png) |
| ![Arcade, hardware inside](arcade/renders/02_hardware_inside_front.png) | ![Radio, hardware inside](radio/renders/02_hardware_inside_front.png) | ![Tower, hardware inside](tower/renders/02_hardware_inside_front.png) |

| | Arcade | Radio | Tower |
|---|---|---|---|
| Idea | One dark ribbon flows from under the nose over the controls and up into the screen, between two soft curved cheeks | Retro table radio; the knob is the tuning dial | Slim column with a narrow waist and fine ribs that twist as they rise; a leaning cut opens a petal-shaped face |
| Size (mm) | 114 wide, 129 deep, 141 high | Body 158 wide, 104 high, 50 deep, leaning back 12° on two feet | 91 wide, 77 deep, 173 high; 184 with the knob |
| Printed parts | 9 | 11 | 10 |
| A1 mini plates | 3 | 2 | 2 |
| Print time, PETG (slicer estimate) | 8 h | 7 h 20 min | 10 h 10 min |
| Filament (slicer estimate) | 215 g | 183 g | 174 g |
| M3 × 8 countersunk | 2 | 6 | 2 |
| M3 × 10 countersunk | 16 | 16 | 15 |

## Files
- `<case>/*_Case.FCStd`: FreeCAD file with the printed parts (**CASE**) and the hardware (**HARDWARE**). `step/` has each part, `renders/` has the pictures.
- `../../../output/print/optional-cases/<case>/*_all_parts.3mf`: Bambu Studio project with every part, already oriented on its plates. Open it, choose your filament, slice, print.
- The same folder has one STL per part, already oriented. `_x2` in the name means print two.
- `source/`: the Python scripts that build the cases (see the end).

## Print settings
A1 mini, 0.4 mm nozzle, 0.20 mm layers, 4 walls, 25 % gyroid infill, **no supports**. The 3MF files are set to PETG on the textured plate. To print parts in different colours, move them to separate plates.

Don't use metal- or carbon-filled filament for the part in front of the radar (Arcade: Screen_Panel, Radio: Front_Shell, Tower: Petal_Face). It can block the radar.

The Arcade's Ribbon prints standing on its side, 84 mm tall. Keep the automatic brim on.

Print the Board_Frame first (10 minutes) and try it on the real board before the big parts.

## Assembly
Screws go straight into the plastic (2.9 mm holes). Tighten gently. Plug the wires in as you go; wiring is in [pinout.md](../../../docs/pinout.md).

**Every case, first:** the board sits behind the window and the Board_Frame holds it by its 4 brass nuts (4 × M3 × 10). The camera goes in its pocket under the Camera_Bar (2 × M3 × 8). Keys clip in from outside. The KY-040 goes in from behind with its nut outside, then the knob pushes on.

**Arcade**
1. Keys and KY-040 into the Ribbon, then slide the Ribbon in from the front. 2 × M3 × 10 from below.
2. Camera, light sensor, radar and board onto the Screen_Panel. Hook its top edge in first, then press the lower edge home; it locks the Ribbon. 2 × M3 × 10 from the back.
3. CO board down into its rails on the Back_Cover, SEN69C with the 2 clamps (2 × M3 × 10).
4. Back_Cover on, USB cable through the arch at the bottom (6 × M3 × 10).

**Radio**
1. CO board into the Front_Shell first; the other parts block it later.
2. Camera, light sensor and radar with their bars (6 × M3 × 8), then the board, keys and KY-040.
3. SEN69C onto the Back_Cover with the 2 clamps (2 × M3 × 10).
4. Back_Cover on (6 × M3 × 10), **then** the feet (4 × M3 × 10). With the feet on, the cover can't slide in.

**Tower**
1. CO board down into its rails on the Rear_Panel, SEN69C with the 2 clamps (2 × M3 × 10).
2. Camera, light sensor, radar and board onto the Petal_Face.
3. Hook both panels in at the bottom and tilt them shut. USB cable out through the arch at the back.
4. Keys (without keycaps) and KY-040 into the Crown. Crown on (5 × M3 × 10); it locks both panels. Then the keycaps and the Twist_Knob.
5. Foot on (4 × M3 × 10).

The microSD card can only be reached by opening the case. This is the same for all three.

## What was checked
| Check | Result |
|---|---|
| Printed parts against each other and against all hardware, with room for plugs on all 28 header pins | no overlap |
| Same check with the plain 35 × 48 mm screen (the CAD model is the touch version) | no overlap |
| Assembly order, by moving or tilting the parts step by step | nothing collides, apart from the Radio cover once the feet are on |
| SEN69C openings | not covered: 228 mm² outlet, 78 mm² inlet (needed: 148 and 56) |
| Camera view, 48° cone | clear |
| Camera ribbon route | 62, 66 and 69 mm; the ribbon is 78 mm |
| Mesh of every STL | closed, no errors |
| Slicing in Bambu Studio | every part and every full plate slices without a warning |
| Overhangs | only sideways screw holes, key cut-outs and short bridges (longest about 16 mm) |
| Tipping, from estimated weights | Centre of gravity inside the feet. The Tower is the least stable: it tips backwards at about 16°, the Arcade at about 20° |

## Not proven yet
- Nothing has been printed, so real fit, sensor readings and radar range in these cases are unknown.
- Still estimated, as in the main case: CO board connector and probe size, OV5640 depth, KY-040 shaft and bushing, key switch and keycap shape. Also the exact position of the light chip on the VEML7700 board.
- The battery space is only reserved. The battery is not used.

## Rebuilding
In FreeCAD 26.3 (Python console), with `source/` on `sys.path`:

```python
import arcade, check, finish
case = arcade.make()
print(check.clashes(case))      # [] = no overlap
finish.export(case, 'arcade')   # writes the FCStd, STEP and STL files

import studio                   # pictures
studio.picture(case, r'C:\temp\front.png', (0.5, 1, -0.33), ghost=True)      # ghost = see the hardware inside
```

`caselib.py` holds the shared mounts and reads the hardware from `Pebble_Case.FCStd`. The 3MF files are not rebuilt by the script; they come from Bambu Studio.
