# Getting started

Install the [dependencies](dependencies.md) and run commands from the repository root.
The checked-in [split configuration](../config/21256.18_D/config.yml) uses the
debug kernel for `21256.18_D` (kernel version `17489.0`).

## Check the originals

Place your copies of both files at these paths.

```text
orig/21256.18_D/xboxkrnld.exe
orig/21256.18_D/xboxkrnld.pdb
```

Run `python configure.py check` to compare the files to the
[SHA-1 manifest](../config/21256.18_D/orig.sha1). This works offline with
Python alone. If a file is missing, check its path and spelling. If a hash
differs, check that the executable and PDB both come from this exact build.

## Build and compare

```sh
python configure.py
ninja
```

The initial configure step writes `build.ninja`. Ninja checks the originals,
downloads tools as needed and runs Jeff to split the kernel. The project already
includes [symbols](../config/21256.18_D/symbols.txt) and
[split ranges](../config/21256.18_D/splits.txt). Keep those files in place.

After the split, configuration runs again to create the source build rules,
`objdiff.json` and `compile_commands.json`. The default build compiles sources
and creates `build/21256.18_D/report.json`. Open the repository in
[objdiff](../README.md#diffing) to compare individual functions.

- Use `ninja all_source` to compile source objects without generating a report.
  This is also the default target with `--no-progress` or `--non-matching`.
- Run `python configure.py progress` to print an existing report.
- If a split introduces new units, see [refreshing objects.json](objects.md#refresh-after-a-split).

## Test the build tools

Run `python -m unittest discover -s tests -v` to exercise the tooling with
temporary inputs. These tests run without the kernel or Xbox 360 compiler.
