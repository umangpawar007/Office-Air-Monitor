# Optional cases: Arcade, Radio, Tower

Three alternatives to the main [Pebble case](../README.md) for the same hardware and wiring. The Pebble stays the main case.

**State: designed and checked in CAD, and sliced for a Bambu Lab A1 mini. Not printed or fitted yet.**

| Arcade | Radio | Tower |
|---|---|---|
| ![Arcade](arcade/renders/01_front.png) | ![Radio](radio/renders/01_front.png) | ![Tower](tower/renders/01_front.png) |
| ![Arcade, hardware inside](arcade/renders/02_hardware_inside_front.png) | ![Radio, hardware inside](radio/renders/02_hardware_inside_front.png) | ![Tower, hardware inside](tower/renders/02_hardware_inside_front.png) |

| | Arcade | Radio | Tower |
|---|---|---|---|
| Idea | Mini arcade cabinet; the knob is the ball-top stick | Retro table radio; the knob is the tuning dial | Art-deco skyscraper; the knob is the crown |
| Size (mm) | 96 wide, 115 deep, 142 high | Body 158 wide, 104 high, 50 deep, leaning back 12° on two feet | 96 wide, 90 deep, 142 high plus the crown (about 33) |
| Printed parts | 9 | 11 | 7 |
| A1 mini plates | 2 | 2 | 2 |
| Print time, PETG (slicer estimate) | 6 h 40 min | 7 h 20 min | 7 h 15 min |
| Filament (slicer estimate) | 199 g | 183 g | 167 g |
| M3 × 8 countersunk | 14 | 6 | 2 |
| M3 × 10 countersunk | 6 | 16 | 12 |

## Files
- `<case>/P27_*_Case.FCStd`: FreeCAD file with the printed parts (**CASE**) and the hardware (**HARDWARE**). `step/` has each part, `renders/` has the pictures.
- `../../../output/print/optional-cases/<case>/P27_*_all_parts.3mf`: Bambu Studio project with every part, already oriented on two plates. Open it, choose your filament, slice, print.
- The same folder has one STL per part, already oriented. `_x2` in the name means print two.
- `source/`: the Python scripts that build the cases (see the end).

## Print settings
A1 mini, 0.4 mm nozzle, 0.20 mm layers, 4 walls, 25 % gyroid infill, **no supports**. The 3MF files are set to PETG on the textured plate. To print parts in different colours, move them to separate plates.

Don't use metal- or carbon-filled filament for the part in front of the radar (Arcade: Marquee, Radio: Front_Shell, Tower: Front_Panel). It can block the radar.

Print the Board_Frame first (10 minutes) and try it on the real board before the big parts.

## Assembly
Screws go straight into the plastic (2.9 mm holes). Tighten gently. Plug the wires in as you go; wiring is in [pinout.md](../../../docs/pinout.md).

**Every case, first:** the board sits behind the window and the Board_Frame holds it by its 4 brass nuts (4 × M3 × 10). The camera goes in its pocket under the Camera_Bar (2 × M3 × 8). Keys clip in from outside. The KY-040 goes in from behind with its nut outside, then the knob pushes on.

**Arcade**
1. SEN69C into the back of the Body with the 2 clamps (2 × M3 × 10). CO board down into its rails.
2. Light sensor, camera and board onto the Screen_Panel. Radar into the Marquee. Keys and KY-040 into the Control_Deck.
3. Marquee in first, then the Screen_Panel, then the Control_Deck (slide it straight back). 12 × M3 × 8 through the side walls.

**Radio**
1. CO board into the Front_Shell first; the other parts block it later.
2. Camera, light sensor and radar with their bars (6 × M3 × 8), then the board, keys and KY-040.
3. SEN69C onto the Back_Cover with the 2 clamps (2 × M3 × 10).
4. Back_Cover on (6 × M3 × 10), **then** the feet (4 × M3 × 10). With the feet on, the cover can't slide in.

**Tower**
1. CO board down into the Tower_Body from the top.
2. SEN69C up into the Tower_Body from below. The Plinth holds it (4 × M3 × 10).
3. Board, camera, light sensor and radar onto the Front_Panel, then slide the panel down its grooves from the top.
4. Keys and KY-040 into the Roof, roof on (4 × M3 × 10).

The microSD card can only be reached by opening the case. This is the same for all three.

## What was checked
| Check | Result |
|---|---|
| Printed parts against each other and against all hardware, with room for plugs on all 28 header pins | no overlap |
| Same check with the plain 35 × 48 mm screen (the CAD model is the touch version) | no overlap |
| Assembly order, by moving the parts step by step | nothing collides, apart from the Radio cover once the feet are on |
| SEN69C openings | not covered: 228 mm² outlet, 78 mm² inlet (needed: 148 and 56) |
| Camera view, 48° cone | clear |
| Camera ribbon route | 59, 66 and 62 mm; the ribbon is 78 mm |
| Mesh of every STL | closed, no errors |
| Slicing in Bambu Studio | every part and every full plate slices without a warning |
| Overhangs | only sideways screw holes and short bridges (longest about 18 mm, above the Tower's SEN69C window) |
| Tipping, from estimated weights | centre of gravity well inside the feet |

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
```

`p27lib.py` holds the shared mounts and reads the hardware from `P27_Pebble_Case.FCStd`. The 3MF files are not rebuilt by the script; they come from Bambu Studio.
