# Summer Carnival '92: Recca — NES Recompilation

**An experimental native Windows recompilation project for the Famicom shoot-'em-up _Summer Carnival '92: Recca_.**

> **Status: Work in progress.** The repository currently contains licensing material; no public source build, playable Windows executable, or ROM launcher is available yet. This README describes the project goals and the upstream NESRecomp workflow, not features that have been verified in this repository.

## Overview

This project aims to bring _Summer Carnival '92: Recca_ to modern Windows PCs through **static recompilation**, using [mstan's NESRecomp](https://github.com/mstan/nesrecomp). NESRecomp translates 6502 machine code from an NES ROM into generated C that can be compiled into native machine code. A compatible NES runtime is still required to provide graphics, audio, input, timing, and cartridge hardware behavior.

The goal is to preserve the original game's fast-paced shooting gameplay while providing a straightforward way for users to build and launch the game using their own legally obtained ROM.

## Planned Features

- Native Windows x64 game executable using NESRecomp-generated code
- NES/Famicom PPU, APU, controls, timing, and mapper integration
- Keyboard and compatible gamepad input
- Graphical launcher for selecting and validating a local ROM
- Local ROM-to-native-build workflow
- Reproducible build instructions and a ROM-free release package
- Testing and documentation of game-specific compatibility problems

**These are development targets, not confirmed completed features.**

## Requirements

For the initial recompilation workflow:

- Windows 10 or 11 (x64)
- [NESRecomp Windows CLI](https://github.com/mstan/nesrecomp/releases)
- Your own legally obtained _Summer Carnival '92: Recca_ NES/Famicom ROM
- A C/C++ build toolchain compatible with NESRecomp's generated build scripts (for example, Visual Studio C++ Build Tools and CMake)

Additional runner or launcher dependencies will be documented once implementation is committed.

## Getting Started — Initial Code Generation

Download and extract the official `nesrecomp-cli-windows-x86_64.zip` from the NESRecomp releases page.

Open PowerShell in the extracted CLI directory and run:

```powershell
.\nesrecomp.exe build `
  --rom "C:\Path\To\Your\Recca.nes" `
  --output "C:\Projects\ReccaNESRecomp"
```

Then try compiling the generated library:

```powershell
Set-Location "C:\Projects\ReccaNESRecomp"
.\build.ps1
```

**Important:** This produces generated C source and a static library. **It does not create a playable Windows game by itself.** A complete port requires a compatible game-specific runner, configuration, runtime integration, and testing. These instructions are for the upstream CLI, not a verified build of this repository.

## Technical Focus

_Recca_ is a demanding NES shoot-'em-up. Integration work should pay attention to:

- Cartridge mapper identification and bank switching, especially MMC3 behavior where applicable
- IRQ/NMI behavior and accurate PPU timing
- Background scrolling, sprite priority, palettes, and visual effects
- NES APU audio and synchronization
- Accurate control input and frame pacing
- Missing code dispatch targets and interpreter fallback diagnostics

Compatibility with any particular ROM revision, translation patch, or mapper configuration must be verified before it is claimed.

## Development Status

| Component | Status |
| --- | --- |
| Public project repository | Created |
| License file | Present |
| Game-specific source and configuration | Not yet published |
| Playable Windows executable | Not yet published or verified |
| GUI ROM launcher | Not yet published |
| ROM-free release ZIP | Not yet published |

Updates will be reflected here as working code and reproducible test results become available.

## ROMs and Copyright

**No game ROM is included or provided by this project.** Users must supply their own legally obtained game copy.

Do not submit ROM files, extracted copyrighted game assets, or unauthorized ROM-derived generated code/binaries to this repository. Static recompilation does not automatically eliminate copyright restrictions on the original game.

_Summer Carnival '92: Recca_ and its associated intellectual property belong to their respective rights holders. This is an independent, unofficial project and is not affiliated with or endorsed by those rights holders.

## Credits

- **Original game:** _Summer Carnival '92: Recca_ — Naxat Soft / KID
- **Recompilation framework:** [NESRecomp by mstan](https://github.com/mstan/nesrecomp)
- **Repository/project:** [omegakatana92](https://github.com/omegakatana92)

Thanks to the NESRecomp contributors and the retro game development community.

## License

This repository contains a [GNU General Public License version 2](LICENSE) license document. The precise licensing of future project code, upstream integrations, and third-party dependencies must be reviewed as those files are added. The repository license does **not** grant rights to the original game's ROM, code, graphics, music, or other copyrighted assets.

## Links

- [This repository](https://github.com/omegakatana92/Summer-Carnival-92-Recca-Recomp)
- [NESRecomp framework](https://github.com/mstan/nesrecomp)
- [NESRecomp releases](https://github.com/mstan/nesrecomp/releases)
