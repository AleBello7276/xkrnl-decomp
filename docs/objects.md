# `objects.json`

[`objects.json`](../config/21256.18_D/objects.json) groups kernel units by library.
Each key in `objects` must match a split unit name exactly. For example,
`ke_d/entry.s` resolves to `src/ke_d/entry.s` because the build adds `src/`.

## Refresh after a split

After Jeff writes `build/21256.18_D/config.json`, run `python gen_objects.py`
from the project root. The script adds new units as `MISSING` and keeps existing
library settings, object options and statuses. It leaves units absent from the
new split in place so you can review removals manually.

New units are grouped by their first directory, with top-level files in `_misc`.
Pass `--include-gaps` to add generated gap-fill units. Use `--out` to write a
separate file. The script reads existing settings from the selected output file.

## Format

```json
{
    "ke_d": {
        "progress_category": "main",
        "mw_version": "X360/16.00.11886.00",
        "cflags": "base",
        "objects": {
            "ke_d/kernlini.c": "NonMatching",
            "ke_d/entry.s": "Matching"
        }
    }
}
```

The library selects a progress category and compiler flags from
[`config.json`](../config/21256.18_D/config.json). The `mw_version` field selects
the Xbox 360 compiler version. Each object can specify a status string or an
object with a `status` field and overrides such as `extra_cflags`.
