# OV5640 green lines: what was tested (2026-10-19/20)

## Symptom
- Photos and live view showed short green horizontal dashes stacked into vertical "dotted lines", in fixed columns
  (for example x = 341 and 980 in a 1024x768 photo).
- The same artefact was seen on the XIAO ESP32S3 Sense with the same camera module.

## Method
- Remote tuning commands (firmware v0.4.2+, `oam/office/cmd/cam_*` through HA): `cam_reg` (raw register read/write),
  `cam_photo_size`, `cam_photo_q`, `cam_xclk` (applied after a reboot).
- After each change a snapshot was taken and a browser script measured green excess per column, or counted pixels that
  differ from their column's median on the colour-bar test pattern.

## Results
| Change | Effect |
|---|---|
| Frame size VGA/SVGA/XGA/HD/UXGA | Present at every size, in roughly the same sensor columns |
| XCLK 20 -> 10 MHz | No change |
| PLL multiplier 200 -> 100 (`0x3036`) | No change |
| PCLK divider 4 -> 2 or 8 (`0x3824`) | No real change |
| PCLK polarity inverted (`0x4740`) | Image cannot be decoded (the original polarity is correct) |
| DVP drive strength 4x -> 1x (`0x302C`) | Worse |
| JPEG mode 3 (`0x4713`) | Slightly fewer |
| ISP blocks off (`0x5000 = 00`) | No change |
| **Colour-bar test pattern (`0x503D = 80`)** | **Dashes still present**: the cause is after the pixel array (sensor ISP/JPEG/output stage) |
| **JPEG quality 12 -> 20 -> 25 -> 30** | Dashes get shorter and fainter; almost invisible from q25 |

## Decision
- OV5640 defaults: photo XGA q25, live HVGA q30.
- Most likely cause: this OV5640 module (the artefact stays on a synthetic test pattern and followed the module from the
  XIAO to the Waveshare board).
- **2026-10-20: Umang replaced the camera with an OV2640.** Firmware 0.4.6 detects the model at boot; the OV2640 uses its
  own tuning keys (photo XGA q12, live HVGA q25).
- **Later on 2026-10-20 the OV5640 was fitted again**, because the OV2640 module loaded the shared I2C bus
  (see `CHANGELOG.md`). Photos have been QSXGA q25 since firmware 0.5.1.
