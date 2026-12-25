# Enclosure "FLOAT 01 / Pebble" — v7c (2026-10-30)

File: `Pebble_Case.FCStd`. Group **CASE (printed)** = printed parts, **HARDWARE** = what goes inside (Waveshare board and SEN69C from the vendor STEP files, the rest are envelopes). Print files in `../../output/print/`, each part as STEP in `step/`, images in `renders/`.

Design: 86 × 78 × 30 head tilted back 20° on one oval neck, 88 × 64 × 18 base with the CLOCK and SELECT keys and the KY-040.

Three optional cases for the same hardware (Arcade, Radio, Tower) are in [optional-cases](optional-cases/README.md).

## Parts
| Part | Notes |
|---|---|
| Head shell | Front edge all round: 1.6 mm straight chamfer at 30° from vertical (was a 1.6 mm round, which printed badly face-down). Screen window 32.0 × 41.7, straight through (v7c, after the v7b print let the screen slip out): 0.5 mm round the 31 mm picture width, top edge at the picture top so the glass keeps a 2 mm frame there, 0.5 mm below the picture. Umang measured the glass at ~35 × 48 mm, so the front wall holds it by ~1.5 mm at each side. Glass pocket 0.1 mm per side with 10 grip ribs. Camera hole as in v6: 6.0 mm at the lens narrowing to 4.0 mm at the face (small and discreet; it may crop the picture edges slightly). Light / radar 5-pin header slots 14.0 × 3.6 in 16.0 × 5.6 collars. **No vents** (sides, top and floor closed). Floor: two identical openings matching the neck channels, 2 × M3 clearance holes on the centre line |
| Screen clamp | Flat frame on the board's 4 corner nuts, 4 preload pads, 2 × M3 × 8 into the head |
| Back cover | 4 × M3 × 8 countersunk. SEN69C: 4 side arms + 1 arm at each end snap over its front face, 6 mm cable gap, 12 × 7 cable hole. CO: 4 snap arms on the long sides, 8 mm gap, top stop, bottom edge free for the cable |
| Neck | Oval 49 × 20, 2 mm walls. **Two identical channels ~19 × 16** (left = USB-C plug straight up into the board, right = wires; either works), 7 mm centre rib carrying all screws. Head end: 2 × M3 × 10 from inside the head into the rib (no pegs; the oval locates it). Base end: hollow foot 8 mm into the base on a 45° seat, 2 × M3 × 20 from under the base plate into the rib |
| Base shell | Flat top, MX switches clip straight in (1.5 mm plate from inside), M7 hole for the KY-040, oval socket + sleeve for the neck, USB cable exit at the back 18 × 12 |
| Base plate | 4 × M3 × 10 countersunk into the base, 2 posts on the centre line + countersunk holes for the neck screws. **Tail**: a 17.6 mm tongue through the USB notch (under the cable) into a 3.5 mm bridge and two 18 mm prongs reaching 44 mm behind the base, under the head — keeps the device from tipping backward (balance point ~53 mm inside the support instead of ~12 mm). Stick-on feet under the plate **and under both prong ends** |

## Print file
- `output/print/Pebble_final_all_parts.stl` = all 6 parts on one plate, with the latest head shell (v7c), already oriented, 200 × 194 mm (fits a 220 × 220 bed).
- `output/print/Pebble_v7c_head_shell.stl` = **only the head shell** (v7c), face down, 86 × 78 mm, for replacing a v7b head. The other parts did not change.

| Part | Orientation on the plate |
|---|---|
| Head shell | front face down |
| Back cover | inner face down, snap arms up |
| Screen clamp | flat, screw side down |
| Neck | standing on its foot |
| Base shell | top face down |
| Base plate | as installed |

Checked: every part watertight, nothing needs supports; the face-down head has a 30° chamfer on its outer front edge; the window and camera hole have no overhang. The top edge of the two neck openings in the head floor prints as a short bridge (head printed face-down).

Suggested for a 0.4 mm nozzle: 0.2 mm layers, 0.45 mm line width, 4 walls, 25 % gyroid infill (base plate 100 % for weight), no supports, brim off. PETG preferred for the back cover (snap arms). Walls are sized in line-width multiples; M3 holes are 2.9 mm (screws thread into the plastic), clearance holes 3.5 mm, sliding fits 0.15 mm.

## Hardware
M3 countersunk: 6 × M3 × 8 (4 back cover, 2 screen clamp), 6 × M3 × 10 (4 base plate, 2 neck at the head), 2 × M3 × 20 (neck at the base). Straight USB-C cable (plug body ≤ 11 × 6.5 mm). 4 stick-on rubber feet.

## Assembly order
1. Board into the glass pocket, screen clamp on with 2 × M3 × 8.
2. Light sensor + radar onto their header slots, camera into its holder.
3. USB-C plug up through the base exit, the neck's left channel and the head floor into the board. Wires through the right channel.
4. Neck onto the head (the oval locates it) and screw from inside with 2 × M3 × 10.
5. Neck foot into the base socket, base plate on, 2 × M3 × 20 up into the neck and 4 × M3 × 10 into the base.
6. SEN69C and CO snap onto the back cover, cables through their holes, cover on with 4 × M3 × 8.

## Still estimated (measure if convenient)
1. CO board connector position and probe size (DFRobot gives only 37 × 32).
2. OV5640 head + heat-sink depth.
3. KY-040 shaft / bushing (EC11 20 / 7 mm).
