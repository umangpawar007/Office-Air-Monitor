# Status: iot-office-air-monitor
Updated: 2026-12-25 · Phase: in use, finish plan complete · Status: active

## Now
Firmware **0.6.1-ws** was installed over the air and confirmed on 2026-10-30. The case is printed (v7b); a new head shell (v7c) was exported for reprint. The Home Assistant dashboard is `/office-air-monitor`.

The device itself has not been checked since 2026-10-30. The 2026-12-24 cleanup changed files only.

Three optional cases (Arcade, Radio, Tower) were designed on 2026-12-25: [optional-cases](../hardware/enclosure/optional-cases/README.md). The Arcade and Tower were redesigned the same day (D-14). All three are checked in CAD and sliced, but not printed.

## Next action
Nothing is pending. Pick an open item when wanted. For a firmware change, follow [sop.md](sop.md) section 7.

## Open items (not blocking)
- **Desk presence at 1–4 ft only** (people sit behind Umang): set the LD2410C maximum gates to about 1.5 m and lower the far-gate sensitivity with the HLKRadarTool app, then tune "Present within" at the desk.
- **Photos:** the pink tint and faint vertical dashes come from this OV5640 module ([details](camera-green-lines.md)). Autofocus can't work on this board because its supply isn't fitted.
- **Head shell v7c:** no record yet that it was printed and fitted.
- **Optional cases:** print the Board_Frame of the chosen case first and try it on the real board.
- **Recovery over USB:** `config/secrets.local.json` is not on umang-ai. Copy it there or make a new one ([sop.md](sop.md), section 3) before the device ever has to be set up again.
- **Battery:** charger current not verified; see the warning in [pinout.md](pinout.md). The battery is not used.
- **Not built:** attendance edit/add/delete from Home Assistant, and a formal 4-hour soak test.
- **Home Assistant leftovers for Umang to delete:** the folder `/config/_to_delete_office_air_monitor/`, and the old "Office Monitor" dashboard with its `office_air_uptime_*` entities.

## Verified
| What | Result | Date |
|---|---|---|
| Update over the air to 0.6.1 | confirmed 12 s after reboot | 2026-10-30 |
| Snapshot | SD copy QSXGA 196 KB, Home Assistant copy QXGA 110 KB | 2026-10-30 |
| Sensors compared with Hue sensors | temperature 24.8 vs 24.5 °C, light 21 vs 18 lx | 2026-10-29 |

The phase-by-phase log up to 2026-10-30 is `progress.md` in the Git tag `pre-cleanup-2026-12-24`.
