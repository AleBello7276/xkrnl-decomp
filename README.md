Xbox 360 Kernel Decompilation
[![Code Progress]][progress] [![Discord Badge]][discord]
=============

[Code Progress]: https://decomp.dev/AleBello7276/xkrnl-decomp.svg?mode=shield&measure=code&label=Code
[Data Progress]: https://decomp.dev/AleBello7276/xkrnl-decomp.svg?mode=shield&measure=data&label=Data
[progress]: https://decomp.dev/AleBello7276/xkrnl-decomp
[Discord Badge]: https://img.shields.io/discord/1330983764272091257?color=%237289DA&logo=discord&logoColor=%23FFFFFF 
[discord]: https://discord.gg/sSxH9jFpqD

A work-in-progress decompilation of the Xbox 360 kernel.

The supported build is `21256.18_D` (kernel version `17489.0`). Supply your own
copy of the kernel executable and its matching debug symbols. Both files stay
local under `orig/21256.18_D/` and are ignored by Git.

| Original file | [Expected SHA-1](config/21256.18_D/orig.sha1) |
| --- | --- |
| `xboxkrnld.exe` | `a303e3404e8dd0b9e9defd38aa6c37e04eb19101` |
| `xboxkrnld.pdb` | `625c54f4f273c66fd7a08e8b2ff7d1167983eeba` |

Info
--------
Join the [Discord server](https://discord.gg/sSxH9jFpqD)

Dependencies
============

Windows
--------

On Windows, it's **highly recommended** to use native tooling. WSL or msys2 are **not** required.  
When running under WSL, [objdiff](#diffing) is unable to get filesystem notifications for automatic rebuilds.

- Install [Python](https://www.python.org/downloads/) and add it to `%PATH%`.
  - Also available from the [Windows Store](https://apps.microsoft.com/store/detail/python-311/9NRWMJP3717K).
- Download [ninja](https://github.com/ninja-build/ninja/releases) and add it to `%PATH%`.
  - Quick install via pip: `pip install ninja`

macOS
------

- Install [ninja](https://github.com/ninja-build/ninja/wiki/Pre-built-Ninja-packages):

  ```sh
  brew install ninja
  ```

- Install [wine-crossover](https://github.com/Gcenx/homebrew-wine):

  ```sh
  brew install --cask --no-quarantine gcenx/wine/wine-crossover
  ```

After OS upgrades, if macOS complains about `Wine Crossover.app` being unverified, you can unquarantine it using:

```sh
sudo xattr -rd com.apple.quarantine '/Applications/Wine Crossover.app'
```

Linux
------

- Install [ninja](https://github.com/ninja-build/ninja/wiki/Pre-built-Ninja-packages).
- For non-x86(_64) platforms: Install wine from your package manager.
  - For x86(_64), [wibo](https://github.com/decompals/wibo), a minimal 32-bit Windows binary wrapper, will be automatically downloaded and used.

Building
========

1. Clone the repository and enter its directory.

   ```sh
   git clone https://github.com/AleBello7276/xkrnl-decomp.git
   cd xkrnl-decomp
   ```

2. Copy `xboxkrnld.exe` and `xboxkrnld.pdb` into `orig/21256.18_D/`.
   Check both files locally without downloading tools or writing build files.

   ```sh
   python configure.py check
   ```

3. Generate the build files and run Ninja.

   ```sh
   python configure.py
   ninja
   ```

Ninja verifies both files before downloading Jeff and splitting the kernel.
Keep both originals in place for future builds. The default build compiles
the configured sources and reports progress. Kernel linking is currently
disabled. See [Getting started](docs/getting_started.md) for troubleshooting
and other build targets.

Diffing
=======

Once the initial build succeeds, an `objdiff.json` should exist in the project root.

Download the latest release from [encounter/objdiff](https://github.com/encounter/objdiff). Under project settings, set `Project directory`. The configuration should be loaded automatically.

Select an object from the left sidebar to begin diffing. Changes to the project will rebuild automatically: changes to source files, headers, `configure.py`, `splits.txt` or `symbols.txt`.

![](assets/objdiff.png)
 
